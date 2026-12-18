"""
Giai doan 7B - Thu thap 6 dac trung am thanh INMP441 qua MQTT de huan luyen Audio Edge AI
Luu du lieu vao: AI_Training/data/raw/audio_data.csv

Cach chay (chon dung khau lenh / am thanh ban dang thu):
    python AI_Training/collector/audio_collector.py --label im_lang
    python AI_Training/collector/audio_collector.py --label bat_den
    python AI_Training/collector/audio_collector.py --label tat_den
    python AI_Training/collector/audio_collector.py --label do_tim
    python AI_Training/collector/audio_collector.py --label vo_tay
Nhan Ctrl + C de dung.
"""

import argparse
import csv
import json
from datetime import datetime
from pathlib import Path
import paho.mqtt.client as mqtt

MQTT_BROKER = "localhost"
MQTT_PORT = 1883
MQTT_TOPIC = "smartroom/audio"

AUDIO_CSV_PATH = Path(__file__).resolve().parents[1] / "data" / "raw" / "audio_data.csv"
CSV_HEADERS = [
    "timestamp",
    "rms_db",
    "zcr",
    "band_low",
    "band_mid_low",
    "band_mid_high",
    "band_high",
    "label",
]
VALID_LABELS = ["im_lang", "bat_den", "tat_den", "do_tim", "vo_tay"]

current_label = ""
sample_count = 0


def ensure_csv_header() -> None:
    AUDIO_CSV_PATH.parent.mkdir(parents=True, exist_ok=True)
    if not AUDIO_CSV_PATH.exists() or AUDIO_CSV_PATH.stat().st_size == 0:
        with AUDIO_CSV_PATH.open("w", newline="", encoding="utf-8") as f:
            csv.writer(f).writerow(CSV_HEADERS)


def on_connect(client, userdata, flags, reason_code, properties=None) -> None:
    if reason_code == 0:
        client.subscribe(MQTT_TOPIC)
        print(f"[MQTT] Da ket noi {MQTT_BROKER}:{MQTT_PORT} -> Lang nghe '{MQTT_TOPIC}'")
        print(f"[Label] Dang thu thap cho khau lenh / am thanh: '{current_label}'")
        print(f"[CSV]   Luu vao: {AUDIO_CSV_PATH}")
        print("[Info]  Hay noi ro khau lenh truoc micro INMP441... (Nhan Ctrl + C de dung)\n")
    else:
        print(f"[MQTT] Ket noi that bai (ma loi: {reason_code})")


def on_message(client, userdata, msg) -> None:
    global sample_count
    payload_str = msg.payload.decode("utf-8", errors="ignore").strip()

    try:
        data = json.loads(payload_str)
        rms_db = float(data["rms_db"])
        zcr = float(data["zcr"])
        b_low = float(data["band_low"])
        b_ml = float(data["band_mid_low"])
        b_mh = float(data["band_mid_high"])
        b_high = float(data["band_high"])
    except (json.JSONDecodeError, KeyError, ValueError, TypeError):
        return

    # Khi thu khau lenh/vo tay, bo qua khung qua nho (im lang) de mau sach hon
    if current_label != "im_lang" and rms_db < -46.0:
        return

    ts = datetime.now().strftime("%Y-%m-%d %H:%M:%S")
    row = [ts, rms_db, zcr, b_low, b_ml, b_mh, b_high, current_label]

    with AUDIO_CSV_PATH.open("a", newline="", encoding="utf-8") as f:
        csv.writer(f).writerow(row)

    sample_count += 1
    print(
        f"[#{sample_count:04d}] {ts} | dB={rms_db:5.1f} | ZCR={zcr:.3f} | "
        f"Bands=[{b_low:5.1f}, {b_ml:5.1f}, {b_mh:5.1f}, {b_high:5.1f}] => {current_label}"
    )


def main() -> None:
    global current_label
    parser = argparse.ArgumentParser(description="Thu thap dac trung am thanh INMP441 (Giai doan 7B)")
    parser.add_argument("--label", required=True, choices=VALID_LABELS)
    args = parser.parse_args()
    current_label = args.label

    ensure_csv_header()
    if hasattr(mqtt, "CallbackAPIVersion"):
        client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="python_audio_collector")
    else:
        client = mqtt.Client(client_id="python_audio_collector")

    client.on_connect = on_connect
    client.on_message = on_message

    try:
        client.connect(MQTT_BROKER, MQTT_PORT, keepalive=60)
        client.loop_forever()
    except ConnectionRefusedError:
        print("[LOI] Khong ket noi duoc Mosquitto Broker!")
    except KeyboardInterrupt:
        print(f"\n[Stop] Da luu {sample_count} mau cho nhan '{current_label}'.")
        client.disconnect()


if __name__ == "__main__":
    main()
