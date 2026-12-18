"""
Giai doan 1 - MQTT Collector
Lang nghe du lieu cam bien tu ESP32-S3 qua MQTT Broker va luu tu dong vao:
    AI_Training/data/raw/sensor_data.csv

Cach chay (tu thu muc goc cua du an):
    python AI_Training/collector/mqtt_collector.py
Nhan Ctrl + C de dung.
"""

import csv
import json
from datetime import datetime
from pathlib import Path
import paho.mqtt.client as mqtt

# Cau hinh MQTT (may tinh dang chay Mosquitto nen dung localhost)
MQTT_BROKER = "localhost"
MQTT_PORT = 1883
MQTT_TOPIC = "smartroom/sensors"

# Duong dan file CSV luu du lieu tho
RAW_DATA_PATH = Path(__file__).resolve().parents[1] / "data" / "raw" / "sensor_data.csv"
CSV_HEADERS = ["timestamp", "temperature", "humidity", "light_level", "ir_detected", "label"]

sample_count = 0


def ensure_csv_header() -> None:
    """Tao file CSV va dong tieu de neu file chua ton tai hoac dang rong."""
    RAW_DATA_PATH.parent.mkdir(parents=True, exist_ok=True)
    if not RAW_DATA_PATH.exists() or RAW_DATA_PATH.stat().st_size == 0:
        with RAW_DATA_PATH.open(mode="w", newline="", encoding="utf-8") as f:
            writer = csv.writer(f)
            writer.writerow(CSV_HEADERS)


def on_connect(client, userdata, flags, reason_code, properties=None) -> None:
    if reason_code == 0:
        print(f"[MQTT] Da ket noi thanh cong toi Broker {MQTT_BROKER}:{MQTT_PORT}")
        client.subscribe(MQTT_TOPIC)
        print(f"[MQTT] Dang lang nghe topic: '{MQTT_TOPIC}'")
        print(f"[CSV]  Du lieu se duoc luu vao: {RAW_DATA_PATH}")
        print("[Info] Cho du lieu tu ESP32-S3... (Nhan Ctrl + C de dung)\n")
    else:
        print(f"[MQTT] Ket noi that bai! Ma loi: {reason_code}")


def on_message(client, userdata, msg) -> None:
    global sample_count
    payload_str = msg.payload.decode("utf-8", errors="ignore").strip()

    try:
        data = json.loads(payload_str)
        temperature = float(data["temperature"])
        humidity = float(data["humidity"])
        light_level = int(data["light_level"])
        ir_detected = int(data["ir_detected"])
    except (json.JSONDecodeError, KeyError, ValueError, TypeError) as exc:
        print(f"[Canh bao] Du lieu nhan duoc khong dung dinh dang JSON: '{payload_str}' ({exc})")
        return

    timestamp = datetime.now().strftime("%Y-%m-%d %H:%M:%S")
    # Cot label de trong o Giai doan 1 (se gan nhan o Giai doan 2)
    row = [timestamp, temperature, humidity, light_level, ir_detected, ""]

    with RAW_DATA_PATH.open(mode="a", newline="", encoding="utf-8") as f:
        writer = csv.writer(f)
        writer.writerow(row)

    sample_count += 1
    print(
        f"[#{sample_count:04d}] {timestamp} | "
        f"Temp={temperature:5.1f} C | Hum={humidity:5.1f} % | "
        f"Light={light_level:4d} | IR={ir_detected}  --> Da luu CSV"
    )


def create_mqtt_client() -> mqtt.Client:
    """Tuong thich ca paho-mqtt v2.x va v1.x."""
    if hasattr(mqtt, "CallbackAPIVersion"):
        return mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="python_csv_collector")
    return mqtt.Client(client_id="python_csv_collector")


def main() -> None:
    ensure_csv_header()
    client = create_mqtt_client()
    client.on_connect = on_connect
    client.on_message = on_message

    print(f"[Start] Dang ket noi toi MQTT Broker {MQTT_BROKER}:{MQTT_PORT} ...")
    try:
        client.connect(MQTT_BROKER, MQTT_PORT, keepalive=60)
        client.loop_forever()
    except ConnectionRefusedError:
        print("\n[LOI] Khong ket noi duoc toi Mosquitto Broker!")
        print("      Hay kiem tra dich vu Mosquitto da chay chua (services.msc -> Mosquitto Broker).")
    except KeyboardInterrupt:
        print(f"\n[Stop] Da dung thu thap. Tong so mau da luu trong phien nay: {sample_count}")
        client.disconnect()


if __name__ == "__main__":
    main()
