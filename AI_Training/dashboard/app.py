"""
Giai doan 6 & 7 - AIoT Web Dashboard 3 Nhanh Edge AI & Luu lich su du doan
- Ket noi MQTT Broker (localhost:1883), lang nghe 3 topic:
    1. smartroom/prediction (Nhanh 1: Moi truong phong + Room AI)
    2. smartroom/health     (Nhanh 2: Suc khoe MAX30102 + Health AI)
    3. smartroom/audio      (Nhanh 3: Am thanh INMP441 + Audio AI)
- Tu dong luu lich su du doan phong vao: AI_Training/data/history/prediction_history.csv
- Chay Web Dashboard thoi gian thuc tai: http://localhost:8000

Cach chay (tu thu muc goc cua du an):
    python AI_Training/dashboard/app.py
Nhan Ctrl + C de dung.
"""

import csv
import json
import threading
from collections import deque
from datetime import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import paho.mqtt.client as mqtt

MQTT_BROKER = "localhost"
MQTT_PORT = 1883
TOPIC_PREDICTION = "smartroom/prediction"
TOPIC_HEALTH = "smartroom/health"
TOPIC_AUDIO = "smartroom/audio"
WEB_HOST = "0.0.0.0"
WEB_PORT = 8000

BASE_DIR = Path(__file__).resolve().parents[1]
HISTORY_CSV_PATH = BASE_DIR / "data" / "history" / "prediction_history.csv"
CSV_HEADERS = [
    "timestamp",
    "temperature",
    "humidity",
    "light_level",
    "ir_detected",
    "label",
    "confidence",
    "inference_us",
]

state_lock = threading.Lock()
history_buffer = deque(maxlen=200)
label_counts = {
    "comfortable": 0,
    "slightly_uncomfortable": 0,
    "uncomfortable": 0,
}
latest_health = None
latest_audio = None
mqtt_status = {"connected": False, "last_update": None}


def ensure_history_csv() -> None:
    HISTORY_CSV_PATH.parent.mkdir(parents=True, exist_ok=True)
    if not HISTORY_CSV_PATH.exists() or HISTORY_CSV_PATH.stat().st_size == 0:
        with HISTORY_CSV_PATH.open("w", newline="", encoding="utf-8") as f:
            csv.writer(f).writerow(CSV_HEADERS)
        return

    with HISTORY_CSV_PATH.open("r", newline="", encoding="utf-8") as f:
        reader = csv.DictReader(f)
        for row in reader:
            try:
                rec = {
                    "timestamp": row["timestamp"],
                    "temperature": float(row["temperature"]),
                    "humidity": float(row["humidity"]),
                    "light_level": int(row["light_level"]),
                    "ir_detected": int(row["ir_detected"]),
                    "label": row["label"],
                    "confidence": float(row.get("confidence", 0.0)),
                    "inference_us": int(row.get("inference_us", 0)),
                }
                history_buffer.append(rec)
                if rec["label"] in label_counts:
                    label_counts[rec["label"]] += 1
            except (KeyError, ValueError, TypeError):
                continue


def append_room_record(rec: dict) -> None:
    with state_lock:
        history_buffer.append(rec)
        if rec["label"] in label_counts:
            label_counts[rec["label"]] += 1
        mqtt_status["last_update"] = rec["timestamp"]

    with HISTORY_CSV_PATH.open("a", newline="", encoding="utf-8") as f:
        csv.writer(f).writerow([rec[col] for col in CSV_HEADERS])


def on_connect(client, userdata, flags, reason_code, properties=None) -> None:
    with state_lock:
        mqtt_status["connected"] = (reason_code == 0)
    if reason_code == 0:
        client.subscribe([(TOPIC_PREDICTION, 0), (TOPIC_HEALTH, 0), (TOPIC_AUDIO, 0)])
        print(f"[MQTT] Da ket noi {MQTT_BROKER}:{MQTT_PORT} -> Lang nghe 3 nhanh AI (Room, Health, Audio)")
    else:
        print(f"[MQTT] Ket noi that bai (ma loi: {reason_code})")


def on_disconnect(client, userdata, disconnect_flags, reason_code=None, properties=None) -> None:
    with state_lock:
        mqtt_status["connected"] = False


def on_message(client, userdata, msg) -> None:
    global latest_health, latest_audio
    payload_str = msg.payload.decode("utf-8", errors="ignore").strip()
    now_str = datetime.now().strftime("%Y-%m-%d %H:%M:%S")

    try:
        data = json.loads(payload_str)
    except json.JSONDecodeError:
        return

    if msg.topic == TOPIC_PREDICTION:
        try:
            rec = {
                "timestamp": now_str,
                "temperature": float(data["temperature"]),
                "humidity": float(data["humidity"]),
                "light_level": int(data["light_level"]),
                "ir_detected": int(data["ir_detected"]),
                "label": str(data["label"]),
                "confidence": float(data.get("confidence", 0.0)),
                "inference_us": int(data.get("inference_us", 0)),
            }
            append_room_record(rec)
            print(f"[RoomAI]   {now_str} | T={rec['temperature']:4.1f}C H={rec['humidity']:4.1f}% => {rec['label']}")
        except (KeyError, ValueError, TypeError):
            pass

    elif msg.topic == TOPIC_HEALTH:
        try:
            rec = {
                "timestamp": now_str,
                "bpm": float(data["bpm"]),
                "spo2": float(data["spo2"]),
                "hrv_rmssd": float(data["hrv_rmssd"]),
                "perfusion_index": float(data["perfusion_index"]),
                "peak_stability": float(data["peak_stability"]),
                "label": str(data.get("label", "unknown")),
            }
            with state_lock:
                latest_health = rec
            print(f"[HealthAI] {now_str} | BPM={rec['bpm']:5.1f} SpO2={rec['spo2']:5.1f}% => {rec['label']}")
        except (KeyError, ValueError, TypeError):
            pass

    elif msg.topic == TOPIC_AUDIO:
        try:
            rec = {
                "timestamp": now_str,
                "rms_db": float(data["rms_db"]),
                "zcr": float(data["zcr"]),
                "band_low": float(data["band_low"]),
                "band_mid_low": float(data["band_mid_low"]),
                "band_mid_high": float(data["band_mid_high"]),
                "band_high": float(data["band_high"]),
                "label": str(data.get("label", "im_lang")),
            }
            with state_lock:
                latest_audio = rec
        except (KeyError, ValueError, TypeError):
            pass


def start_mqtt_thread() -> mqtt.Client:
    if hasattr(mqtt, "CallbackAPIVersion"):
        client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="smartroom_web_dashboard")
    else:
        client = mqtt.Client(client_id="smartroom_web_dashboard")

    client.on_connect = on_connect
    client.on_disconnect = on_disconnect
    client.on_message = on_message

    def _run():
        try:
            client.connect(MQTT_BROKER, MQTT_PORT, keepalive=60)
            client.loop_forever()
        except Exception as exc:
            print(f"[MQTT] Loi ket noi Broker: {exc}")

    threading.Thread(target=_run, daemon=True).start()
    return client


DASHBOARD_HTML = """<!DOCTYPE html>
<html lang="vi">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>Smart Room 3-Branch AIoT Dashboard</title>
<style>
  :root {
    --bg: #0f172a; --card: #1e293b; --border: #334155;
    --text: #f1f5f9; --muted: #94a3b8;
    --green: #22c55e; --amber: #f59e0b; --red: #ef4444; --blue: #38bdf8; --purple: #c084fc;
  }
  * { box-sizing: border-box; margin: 0; padding: 0; font-family: 'Segoe UI', system-ui, sans-serif; }
  body { background: var(--bg); color: var(--text); padding: 20px; max-width: 1200px; margin: 0 auto; }
  header { display: flex; flex-wrap: wrap; justify-content: space-between; align-items: center; gap: 12px; margin-bottom: 18px; }
  h1 { font-size: 1.5rem; font-weight: 700; }
  h2 { font-size: 1.05rem; font-weight: 700; margin-bottom: 10px; color: #e2e8f0; }
  .subtitle { color: var(--muted); font-size: 0.9rem; margin-top: 2px; }
  .badge { padding: 6px 14px; border-radius: 999px; font-size: 0.85rem; font-weight: 600; border: 1px solid var(--border); background: var(--card); }
  .badge.ok { border-color: var(--green); color: var(--green); }
  .badge.err { border-color: var(--red); color: var(--red); }

  .hero { background: var(--card); border: 2px solid var(--border); border-radius: 14px; padding: 18px 20px; margin-bottom: 16px; display: flex; flex-wrap: wrap; justify-content: space-between; align-items: center; gap: 14px; }
  .hero.comfortable { border-color: var(--green); }
  .hero.slightly_uncomfortable { border-color: var(--amber); }
  .hero.uncomfortable { border-color: var(--red); }
  .hero-label { font-size: 1.65rem; font-weight: 800; }
  .hero.comfortable .hero-label { color: var(--green); }
  .hero.slightly_uncomfortable .hero-label { color: var(--amber); }
  .hero.uncomfortable .hero-label { color: var(--red); }
  .hero-meta { color: var(--muted); font-size: 0.88rem; margin-top: 4px; }

  .grid-4 { display: grid; grid-template-columns: repeat(auto-fit, minmax(210px, 1fr)); gap: 14px; margin-bottom: 16px; }
  .grid-2-eq { display: grid; grid-template-columns: 1fr 1fr; gap: 14px; margin-bottom: 16px; }
  .grid-2 { display: grid; grid-template-columns: 2fr 1fr; gap: 14px; margin-bottom: 16px; }
  @media (max-width: 840px) { .grid-2, .grid-2-eq { grid-template-columns: 1fr; } }

  .card { background: var(--card); border: 1px solid var(--border); border-radius: 12px; padding: 16px; }
  .card-title { color: var(--muted); font-size: 0.83rem; margin-bottom: 6px; }
  .card-val { font-size: 1.6rem; font-weight: 700; }
  .card-sub { color: var(--muted); font-size: 0.8rem; margin-top: 4px; }

  .mini-grid { display: grid; grid-template-columns: repeat(3, 1fr); gap: 10px; margin: 12px 0; }
  .mini-box { background: #0f172a; border: 1px solid var(--border); border-radius: 8px; padding: 10px; text-align: center; }
  .mini-val { font-size: 1.25rem; font-weight: 700; margin-top: 2px; }

  .status-banner { display: flex; justify-content: space-between; align-items: center; background: #0f172a; border-radius: 8px; padding: 10px 14px; margin-top: 8px; border-left: 4px solid var(--blue); }
  .status-banner.green { border-left-color: var(--green); }
  .status-banner.amber { border-left-color: var(--amber); }
  .status-banner.red { border-left-color: var(--red); }
  .status-banner.purple { border-left-color: var(--purple); }

  canvas { width: 100%; height: 220px; display: block; }
  .stat-row { margin: 10px 0; }
  .stat-head { display: flex; justify-content: space-between; font-size: 0.85rem; margin-bottom: 4px; }
  .bar-bg { background: #0f172a; height: 10px; border-radius: 99px; overflow: hidden; }
  .bar-fill { height: 100%; border-radius: 99px; transition: width 0.25s; }

  .table-head { display: flex; justify-content: space-between; align-items: center; margin-bottom: 10px; }
  .btn { background: var(--blue); color: #0f172a; text-decoration: none; font-weight: 600; font-size: 0.84rem; padding: 7px 14px; border-radius: 8px; }
  table { width: 100%; border-collapse: collapse; font-size: 0.86rem; }
  th, td { text-align: left; padding: 7px 9px; border-bottom: 1px solid var(--border); }
  th { color: var(--muted); font-weight: 600; }
  .pill { padding: 2px 8px; border-radius: 6px; font-size: 0.78rem; font-weight: 600; }
  .pill.comfortable { background: rgba(34,197,94,0.18); color: var(--green); }
  .pill.slightly_uncomfortable { background: rgba(245,158,11,0.18); color: var(--amber); }
  .pill.uncomfortable { background: rgba(239,68,68,0.18); color: var(--red); }
</style>
</head>
<body>
  <header>
    <div>
      <h1>Smart Room 3-Branch AIoT Dashboard</h1>
      <div class="subtitle">ESP32-S3 N16R8 FreeRTOS 2-Core &bull; Room AI + MAX30102 Health AI + INMP441 Audio AI</div>
    </div>
    <div id="mqttBadge" class="badge">Dang ket noi MQTT...</div>
  </header>

  <!-- NHANH 1: MOI TRUONG PHONG -->
  <section id="heroBox" class="hero">
    <div>
      <div class="card-title">NHANH 1 &bull; DU DOAN MOI TRUONG PHONG (ROOM EDGE AI)</div>
      <div id="aiLabel" class="hero-label">CHO DU LIEU...</div>
      <div id="aiMeta" class="hero-meta">Hay bat ESP32-S3 va kiem tra ket noi MQTT</div>
    </div>
    <div style="text-align:right">
      <div class="card-title">Cap nhat gan nhat</div>
      <div id="lastUpdate" style="font-weight:600">--:--:--</div>
    </div>
  </section>

  <section class="grid-4">
    <div class="card">
      <div class="card-title">Nhiet do (DHT22)</div>
      <div id="valTemp" class="card-val" style="color:#fb7185">-- &deg;C</div>
      <div class="card-sub">GPIO 5</div>
    </div>
    <div class="card">
      <div class="card-title">Do am (DHT22)</div>
      <div id="valHum" class="card-val" style="color:#38bdf8">-- %</div>
      <div class="card-sub">GPIO 5</div>
    </div>
    <div class="card">
      <div class="card-title">Anh sang (LDR)</div>
      <div id="valLight" class="card-val" style="color:#facc15">--</div>
      <div id="subLight" class="card-sub">ADC: -- (GPIO 4)</div>
    </div>
    <div class="card">
      <div class="card-title">Cam bien IR</div>
      <div id="valIr" class="card-val" style="color:#c084fc">--</div>
      <div class="card-sub">Phat hien vat (GPIO 6)</div>
    </div>
  </section>

  <!-- NHANH 2 & NHANH 3: SUC KHOE MAX30102 + AM THANH INMP441 -->
  <section class="grid-2-eq">
    <div class="card">
      <h2>Nhanh 2 &bull; Suc khoe MAX30102 (Health Edge AI)</h2>
      <div class="mini-grid">
        <div class="mini-box">
          <div class="card-title">Nhip tim</div>
          <div id="hBpm" class="mini-val" style="color:#fb7185">-- BPM</div>
        </div>
        <div class="mini-box">
          <div class="card-title">Oxy mau</div>
          <div id="hSpo2" class="mini-val" style="color:#38bdf8">-- %</div>
        </div>
        <div class="mini-box">
          <div class="card-title">HRV (RMSSD)</div>
          <div id="hHrv" class="mini-val" style="color:#22c55e">-- ms</div>
        </div>
      </div>
      <div id="hBanner" class="status-banner">
        <div>
          <div class="card-title" style="margin:0">Trang thai Health AI</div>
          <div id="hLabel" style="font-weight:700;font-size:1.05rem">Chua co du lieu (Dat tay len MAX30102)</div>
        </div>
        <div id="hSub" class="card-sub" style="text-align:right">PI: --% | SD: --</div>
      </div>
    </div>

    <div class="card">
      <h2>Nhanh 3 &bull; Am thanh INMP441 (Audio Edge AI)</h2>
      <div class="stat-row" style="margin-top:6px">
        <div class="stat-head"><span>Muc am luong (Kalman dB)</span><span id="aDb">-- dB</span></div>
        <div class="bar-bg"><div id="aDbBar" class="bar-fill" style="width:0%;background:var(--purple)"></div></div>
      </div>
      <div class="mini-grid" style="grid-template-columns: repeat(4, 1fr);">
        <div class="mini-box"><div class="card-title">Tram</div><div id="aB1" class="mini-val" style="font-size:0.95rem">--</div></div>
        <div class="mini-box"><div class="card-title">Trung-T</div><div id="aB2" class="mini-val" style="font-size:0.95rem">--</div></div>
        <div class="mini-box"><div class="card-title">Trung-C</div><div id="aB3" class="mini-val" style="font-size:0.95rem">--</div></div>
        <div class="mini-box"><div class="card-title">Cao</div><div id="aB4" class="mini-val" style="font-size:0.95rem">--</div></div>
      </div>
      <div id="aBanner" class="status-banner purple">
        <div>
          <div class="card-title" style="margin:0">Nhan dien Am thanh / Khau lenh</div>
          <div id="aLabel" style="font-weight:700;font-size:1.05rem">Chua co du lieu INMP441</div>
        </div>
        <div id="aSub" class="card-sub" style="text-align:right">ZCR: --</div>
      </div>
    </div>
  </section>

  <!-- BIEU DO & THONG KE -->
  <section class="grid-2">
    <div class="card">
      <div class="card-title" style="margin-bottom:10px">Bieu do Nhiet do (&deg;C - do) &amp; Do am (% - xanh) gan nhat</div>
      <canvas id="trendChart" width="700" height="220"></canvas>
    </div>
    <div class="card">
      <div class="card-title" style="margin-bottom:10px">Thong ke lich su Room AI</div>
      <div class="stat-row">
        <div class="stat-head"><span>Thoai mai (comfortable)</span><span id="cntComf">0</span></div>
        <div class="bar-bg"><div id="barComf" class="bar-fill" style="width:0%;background:var(--green)"></div></div>
      </div>
      <div class="stat-row">
        <div class="stat-head"><span>Hoi kho chiu (slightly)</span><span id="cntSlight">0</span></div>
        <div class="bar-bg"><div id="barSlight" class="bar-fill" style="width:0%;background:var(--amber)"></div></div>
      </div>
      <div class="stat-row">
        <div class="stat-head"><span>Kho chiu (uncomfortable)</span><span id="cntUncomf">0</span></div>
        <div class="bar-bg"><div id="barUncomf" class="bar-fill" style="width:0%;background:var(--red)"></div></div>
      </div>
      <div class="card-sub" style="margin-top:16px" id="totalCount">Tong so mau lich su: 0</div>
    </div>
  </section>

  <section class="card">
    <div class="table-head">
      <div class="card-title" style="margin:0">Lich su du doan Room AI gan nhat (20 ban ghi)</div>
      <a class="btn" href="/api/download">Tai file CSV lich su</a>
    </div>
    <div style="overflow-x:auto">
      <table>
        <thead>
          <tr><th>Thoi gian</th><th>Nhiet do</th><th>Do am</th><th>Anh sang</th><th>IR</th><th>Du doan AI</th><th>Tu tin</th><th>Toc do</th></tr>
        </thead>
        <tbody id="histBody"></tbody>
      </table>
    </div>
  </section>

<script>
const ROOM_VN = {
  comfortable: "THOAI MAI (comfortable)",
  slightly_uncomfortable: "HOI KHO CHIU (slightly)",
  uncomfortable: "KHO CHIU (uncomfortable)"
};
const HEALTH_VN = {
  resting_normal: "NGHI NGOI / BINH THUONG",
  stressed_elevated: "CANG THANG / NHIP TANG",
  post_exercise: "VUA VAN DONG",
  motion_artifact: "RUNG TAY! GIU YEN"
};
const AUDIO_VN = {
  im_lang: "IM LANG (Yen tinh)",
  bat_den: "KHAU LENH: BAT DEN",
  tat_den: "KHAU LENH: TAT DEN",
  do_tim: "KHAU LENH: DO TIM",
  vo_tay: "SU KIEN: VO TAY / ON"
};

function drawChart(items) {
  const canvas = document.getElementById("trendChart");
  const ctx = canvas.getContext("2d");
  const W = canvas.width, H = canvas.height;
  ctx.clearRect(0, 0, W, H);
  if (!items.length) {
    ctx.fillStyle = "#94a3b8"; ctx.font = "14px Segoe UI";
    ctx.fillText("Chua co du lieu bieu do...", 20, H / 2);
    return;
  }
  const data = items.slice(-40);
  const padL = 38, padR = 16, padT = 14, padB = 24;
  const plotW = W - padL - padR, plotH = H - padT - padB;

  ctx.strokeStyle = "#334155"; ctx.lineWidth = 1;
  ctx.fillStyle = "#94a3b8"; ctx.font = "11px Segoe UI";
  for (let v = 0; v <= 100; v += 25) {
    const y = padT + plotH * (1 - v / 100);
    ctx.beginPath(); ctx.moveTo(padL, y); ctx.lineTo(W - padR, y); ctx.stroke();
    ctx.fillText(String(v), 6, y + 4);
  }
  const plotLine = (key, color) => {
    ctx.strokeStyle = color; ctx.lineWidth = 2.5; ctx.beginPath();
    data.forEach((d, i) => {
      const x = padL + (data.length === 1 ? plotW / 2 : (i / (data.length - 1)) * plotW);
      const val = Math.max(0, Math.min(100, d[key]));
      const y = padT + plotH * (1 - val / 100);
      if (i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);
    });
    ctx.stroke();
  };
  plotLine("humidity", "#38bdf8");
  plotLine("temperature", "#fb7185");
}

async function refresh() {
  try {
    const res = await fetch("/api/status");
    const data = await res.json();

    const badge = document.getElementById("mqttBadge");
    badge.textContent = data.mqtt_connected ? "MQTT: Da ket noi (3 nhanh)" : "MQTT: Mat ket noi";
    badge.className = "badge " + (data.mqtt_connected ? "ok" : "err");

    if (data.latest) {
      const l = data.latest;
      document.getElementById("heroBox").className = "hero " + l.label;
      document.getElementById("aiLabel").textContent = ROOM_VN[l.label] || l.label;
      document.getElementById("aiMeta").textContent = `Do tu tin: ${l.confidence.toFixed(0)}% | Toc do suy luan: ${l.inference_us} us`;
      document.getElementById("lastUpdate").textContent = l.timestamp;
      document.getElementById("valTemp").textContent = `${l.temperature.toFixed(1)} °C`;
      document.getElementById("valHum").textContent = `${l.humidity.toFixed(1)} %`;
      document.getElementById("valLight").textContent = l.light_level < 2000 ? "SANG" : "TOI";
      document.getElementById("subLight").textContent = `ADC: ${l.light_level} (GPIO 4)`;
      document.getElementById("valIr").textContent = l.ir_detected ? "CO VAT" : "KHONG";
    }

    if (data.health) {
      const h = data.health;
      document.getElementById("hBpm").textContent = `${h.bpm.toFixed(1)} BPM`;
      document.getElementById("hSpo2").textContent = `${h.spo2.toFixed(1)} %`;
      document.getElementById("hHrv").textContent = `${h.hrv_rmssd.toFixed(0)} ms`;
      document.getElementById("hLabel").textContent = HEALTH_VN[h.label] || h.label;
      document.getElementById("hSub").textContent = `PI: ${h.perfusion_index.toFixed(2)}% | SD: ${h.peak_stability.toFixed(0)}ms (${h.timestamp.slice(11)})`;
      const cls = h.label === "resting_normal" ? "green" : (h.label === "motion_artifact" ? "red" : "amber");
      document.getElementById("hBanner").className = "status-banner " + cls;
    }

    if (data.audio) {
      const a = data.audio;
      document.getElementById("aDb").textContent = `${a.rms_db.toFixed(1)} dB`;
      const norm = Math.max(0, Math.min(100, ((a.rms_db + 60) / 55) * 100));
      document.getElementById("aDbBar").style.width = norm.toFixed(0) + "%";
      document.getElementById("aB1").textContent = a.band_low.toFixed(1);
      document.getElementById("aB2").textContent = a.band_mid_low.toFixed(1);
      document.getElementById("aB3").textContent = a.band_mid_high.toFixed(1);
      document.getElementById("aB4").textContent = a.band_high.toFixed(1);
      document.getElementById("aLabel").textContent = AUDIO_VN[a.label] || a.label;
      document.getElementById("aSub").textContent = `ZCR: ${a.zcr.toFixed(3)} (${a.timestamp.slice(11)})`;
    }

    const c = data.counts;
    const total = (c.comfortable || 0) + (c.slightly_uncomfortable || 0) + (c.uncomfortable || 0);
    const pct = (n) => total ? ((n / total) * 100).toFixed(1) : "0.0";
    document.getElementById("cntComf").textContent = `${c.comfortable} (${pct(c.comfortable)}%)`;
    document.getElementById("cntSlight").textContent = `${c.slightly_uncomfortable} (${pct(c.slightly_uncomfortable)}%)`;
    document.getElementById("cntUncomf").textContent = `${c.uncomfortable} (${pct(c.uncomfortable)}%)`;
    document.getElementById("barComf").style.width = pct(c.comfortable) + "%";
    document.getElementById("barSlight").style.width = pct(c.slightly_uncomfortable) + "%";
    document.getElementById("barUncomf").style.width = pct(c.uncomfortable) + "%";
    document.getElementById("totalCount").textContent = `Tong so mau lich su: ${total}`;

    drawChart(data.history);

    const tbody = document.getElementById("histBody");
    tbody.innerHTML = data.history.slice(-20).reverse().map(r => `
      <tr>
        <td>${r.timestamp}</td>
        <td>${r.temperature.toFixed(1)} &deg;C</td>
        <td>${r.humidity.toFixed(1)} %</td>
        <td>${r.light_level < 2000 ? "SANG" : "TOI"} (${r.light_level})</td>
        <td>${r.ir_detected ? "CO" : "KO"}</td>
        <td><span class="pill ${r.label}">${r.label}</span></td>
        <td>${r.confidence.toFixed(0)}%</td>
        <td>${r.inference_us} us</td>
      </tr>
    `).join("");
  } catch (e) { console.error(e); }
}

refresh();
setInterval(refresh, 1500);
</script>
</body>
</html>
"""


class DashboardHandler(BaseHTTPRequestHandler):
    def log_message(self, format, *args):
        return

    def do_GET(self):
        if self.path == "/" or self.path == "/index.html":
            body = DASHBOARD_HTML.encode("utf-8")
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
        elif self.path == "/api/status":
            with state_lock:
                hist = list(history_buffer)
                payload = {
                    "mqtt_connected": mqtt_status["connected"],
                    "last_update": mqtt_status["last_update"],
                    "latest": hist[-1] if hist else None,
                    "health": latest_health,
                    "audio": latest_audio,
                    "counts": dict(label_counts),
                    "history": hist,
                }
            body = json.dumps(payload).encode("utf-8")
            self.send_response(200)
            self.send_header("Content-Type", "application/json; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
        elif self.path == "/api/download":
            if HISTORY_CSV_PATH.exists():
                body = HISTORY_CSV_PATH.read_bytes()
                self.send_response(200)
                self.send_header("Content-Type", "text/csv; charset=utf-8")
                self.send_header("Content-Disposition", 'attachment; filename="prediction_history.csv"')
                self.send_header("Content-Length", str(len(body)))
                self.end_headers()
                self.wfile.write(body)
            else:
                self.send_error(404, "Chua co file lich su")
        else:
            self.send_error(404, "Not Found")


def main() -> None:
    ensure_history_csv()
    mqtt_client = start_mqtt_thread()

    server = ThreadingHTTPServer((WEB_HOST, WEB_PORT), DashboardHandler)
    print("============================================================")
    print("  SMART ROOM 3-BRANCH AIoT WEB DASHBOARD                    ")
    print("============================================================")
    print(f"[Web]  Mo trinh duyet tai:  http://localhost:{WEB_PORT}")
    print(f"[CSV]  Lich su luu tai:     {HISTORY_CSV_PATH}")
    print("[Info] Nhan Ctrl + C de dung Dashboard.\n")

    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\n[Stop] Da dung Web Dashboard.")
        server.shutdown()
        mqtt_client.disconnect()


if __name__ == "__main__":
    main()
