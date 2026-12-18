"""
Giai doan 7A - Thu thap 5 dac trung MAX30102 qua MQTT de huan luyen Edge AI suc khoe
Luu du lieu vao: AI_Training/data/raw/health_data.csv

Cach chay (chon dung nhan trang thai ban dang thu):
    python AI_Training/collector/health_collector.py --label resting_normal
    python AI_Training/collector/health_collector.py --label stressed_elevated
    python AI_Training/collector/health_collector.py --label post_exercise
    python AI_Training/collector/health_collector.py --label motion_artifact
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
MQTT_TOPIC = "smartroom/health"

HEALTH_CSV_PATH = Path(__file__).resolve().parents[1] / "data" / "raw" / "health_data.csv"
CSV_HEADERS = [
    "timestamp",
    "bpm",
    "spo2",
    "hrv_rmssd",
    "perfusion_index",
    "peak_stability",
    "label",
]
VALID_LABELS = ["resting_normal", "stressed_elevated", "post_exercise", "motion_artifact"]

current_label = ""
sample_count = 0


def ensure_csv_header() -> None:
    HEALTH_CSV_PATH.parent.mkdir(parents=True, exist_ok=True)
    if not HEALTH_CSV_PATH.exists() or HEALTH_CSV_PATH.stat().st_size == 0:
        with HEALTH_CSV_PATH.open("w", newline="", encoding="utf-8") as f:
            csv.writer(f).writerow(CSV_HEADERS)


def on_connect(client, userdata, flags, reason_code, properties=None) -> None:
    if reason_code == 0:
        client.subscribe(MQTT_TOPIC)
        print(f"[MQTT] Da ket noi {MQTT_BROKER}:{MQTT_PORT} -> Lang nghe '{MQTT_TOPIC}'")
        print(f"[Label] Dang thu thap cho nhan: '{current_label}'")
        print(f"[CSV]   Luu vao: {HEALTH_CSV_PATH}")
        print("[Info]  Hay dat ngon tay len MAX30102... (Nhan Ctrl + C de dung)\n")
    else:
        print(f"[MQTT] Ket noi that bai (ma loi: {reason_code})")


def on_message(client, userdata, msg) -> None:
    global sample_count
    payload_str = msg.payload.decode("utf-8", errors="ignore").strip()

    try:
        data = json.loads(payload_str)
        bpm = float(data["bpm"])
        spo2 = float(data["spo2"])
        hrv = float(data["hrv_rmssd"])
        pi = float(data["perfusion_index"])
        stability = float(data["peak_stability"])
    except (json.JSONDecodeError, KeyError, ValueError, TypeError) as exc:
        print(f"[Canh bao] Goi tin khong hop le: {payload_str} ({exc})")
        return

    ts = datetime.now().strftime("%Y-%m-%d %H:%M:%S")
    row = [ts, bpm, spo2, hrv, pi, stability, current_label]

    with HEALTH_CSV_PATH.open("a", newline="", encoding="utf-8") as f:
        csv.writer(f).writerow(row)

    sample_count += 1
    print(
        f"[#{sample_count:04d}] {ts} | BPM={bpm:5.1f} | SpO2={spo2:5.1f}% | "
        f"HRV={hrv:5.1f}ms | PI={pi:4.2f}% | SD={stability:5.1f} => {current_label}"
    )


def main() -> None:
    global current_label
    parser = argparse.ArgumentParser(description="Thu thap du lieu MAX30102 cho Edge AI (Giai doan 7A)")
    parser.add_argument(
        "--label",
        required=True,
        choices=VALID_LABELS,
        help="Nhan trang thai dang do (resting_normal, stressed_elevated, post_exercise, motion_artifact)",
    )
    args = parser.parse_args()
    current_label = args.label

    ensure_csv_header()
    if hasattr(mqtt, "CallbackAPIVersion"):
        client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="python_health_collector")
    else:
        client = mqtt.Client(client_id="python_health_collector")

    client.on_connect = on_connect
    client.on_message = on_message

    try:
        client.connect(MQTT_BROKER, MQTT_PORT, keepalive=60)
        client.loop_forever()
    except ConnectionRefusedError:
        print("[LOI] Khong ket noi duoc Mosquitto Broker! Kiem tra dich vu Mosquitto.")
    except KeyboardInterrupt:
        print(f"\n[Stop] Da luu {sample_count} mau cho nhan '{current_label}'.")
        client.disconnect()


if __name__ == "__main__":
    main()
