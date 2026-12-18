"""
Giai doan 4 - Export mo hinh Random Forest sang C Header cho ESP32-S3
Doc mo hinh:   AI_Training/models/random_forest.joblib
Xuat C header: AI_Training/models/room_model.h
Tu dong copy:  include/room_model.h (de PlatformIO bien dich thang vao ESP32-S3)

Cach chay (tu thu muc goc cua du an):
    python AI_Training/training/export_model.py
"""

from pathlib import Path
import shutil
import emlearn
import joblib
import pandas as pd

BASE_DIR = Path(__file__).resolve().parents[1]
PROJECT_ROOT = BASE_DIR.parent
MODEL_PATH = BASE_DIR / "models" / "random_forest.joblib"
TEST_SPLIT_PATH = BASE_DIR / "models" / "test_split.csv"
EXPORT_HEADER_PATH = BASE_DIR / "models" / "room_model.h"
FIRMWARE_HEADER_PATH = PROJECT_ROOT / "include" / "room_model.h"

FEATURE_COLS = ["temperature", "humidity", "light_level", "ir_detected"]
ID_TO_LABEL = {
    0: "comfortable",
    1: "slightly_uncomfortable",
    2: "uncomfortable",
}


def main() -> None:
    if not MODEL_PATH.exists():
        print(f"[Loi] Khong tim thay {MODEL_PATH}. Hay chay train_model.py truoc!")
        return

    model = joblib.load(MODEL_PATH)
    print(f"[1/3] Da tai mo hinh Random Forest ({model.n_estimators} cay, max_depth={model.max_depth})")

    # Chuyen doi mo hinh Scikit-learn sang ma C dang inline (khong can thu vien ngoai tren ESP32-S3)
    cmodel = emlearn.convert(model, method="inline", dtype="float")
    EXPORT_HEADER_PATH.parent.mkdir(parents=True, exist_ok=True)
    cmodel.save(file=str(EXPORT_HEADER_PATH), name="room_model")

    size_kb = EXPORT_HEADER_PATH.stat().st_size / 1024.0
    print(f"[2/3] Da export C header: {EXPORT_HEADER_PATH} ({size_kb:.1f} KB)")

    # Copy sang include/room_model.h cho firmware ESP32-S3
    FIRMWARE_HEADER_PATH.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(EXPORT_HEADER_PATH, FIRMWARE_HEADER_PATH)
    print(f"[3/3] Da sao chep vao firmware: {FIRMWARE_HEADER_PATH}")

    # In 6 mau doi chieu tu tap Test (de kiem tra khop giua Python va ESP32-S3)
    if TEST_SPLIT_PATH.exists():
        test_df = pd.read_csv(TEST_SPLIT_PATH)
        print("\n[Doi chieu] Mot so mau Test va ket qua du doan tu Python:")
        samples = []
        for cls_id in sorted(test_df["label_id"].unique()):
            cls_rows = test_df[test_df["label_id"] == cls_id].head(2)
            samples.append(cls_rows)
        sample_df = pd.concat(samples, ignore_index=True)

        preds = model.predict(sample_df[FEATURE_COLS])
        for idx, (_, row) in enumerate(sample_df.iterrows()):
            pred_id = int(preds[idx])
            print(
                f"  Mau {idx + 1}: Temp={row['temperature']:5.1f}C, Hum={row['humidity']:5.1f}%, "
                f"Light={int(row['light_level']):4d}, IR={int(row['ir_detected'])} "
                f"==> Python du doan: {pred_id} ({ID_TO_LABEL[pred_id]})"
            )

    print("\n[OK] Hoan tat Export! Tiep theo hay nap firmware len ESP32-S3 (pio run -t upload -t monitor).")


if __name__ == "__main__":
    main()
