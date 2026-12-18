"""
Giai doan 7B - Huan luyen & Export mo hinh Edge AI nhan dien am thanh / khau lenh (INMP441)
Doc du lieu:   AI_Training/data/raw/audio_data.csv
Luu bieu do:   AI_Training/models/audio_confusion_matrix.png
Xuat C header: AI_Training/models/audio_model.h -> tu dong copy sang include/audio_model.h

Cach chay (sau khi da thu du du lieu bang audio_collector.py):
    python AI_Training/training/train_audio_model.py
"""

from pathlib import Path
import shutil
import emlearn
import joblib
import matplotlib
import pandas as pd
from sklearn.ensemble import RandomForestClassifier
from sklearn.metrics import ConfusionMatrixDisplay, accuracy_score, classification_report, confusion_matrix
from sklearn.model_selection import train_test_split

matplotlib.use("Agg")
import matplotlib.pyplot as plt

BASE_DIR = Path(__file__).resolve().parents[1]
PROJECT_ROOT = BASE_DIR.parent
RAW_AUDIO_PATH = BASE_DIR / "data" / "raw" / "audio_data.csv"
MODELS_DIR = BASE_DIR / "models"
MODEL_JOBLIB_PATH = MODELS_DIR / "audio_rf.joblib"
EXPORT_HEADER_PATH = MODELS_DIR / "audio_model.h"
FIRMWARE_HEADER_PATH = PROJECT_ROOT / "include" / "audio_model.h"
CM_IMAGE_PATH = MODELS_DIR / "audio_confusion_matrix.png"

FEATURE_COLS = ["rms_db", "zcr", "band_low", "band_mid_low", "band_mid_high", "band_high"]
LABEL_TO_ID = {
    "im_lang": 0,
    "bat_den": 1,
    "tat_den": 2,
    "do_tim": 3,
    "vo_tay": 4,
}
ID_TO_LABEL = {v: k for k, v in LABEL_TO_ID.items()}


def main() -> None:
    if not RAW_AUDIO_PATH.exists():
        print(f"[Loi] Khong tim thay {RAW_AUDIO_PATH}. Hay thu du lieu bang audio_collector.py truoc!")
        return

    df = pd.read_csv(RAW_AUDIO_PATH)
    for col in FEATURE_COLS:
        df[col] = pd.to_numeric(df[col], errors="coerce")
    df["label_id"] = df["label"].map(LABEL_TO_ID)
    df = df.dropna(subset=FEATURE_COLS + ["label_id"]).copy()
    df["label_id"] = df["label_id"].astype(int)

    print(f"[1/4] Tai dataset INMP441 sach: {len(df)} mau, {df['label_id'].nunique()} lop nhan.")
    for lbl_id, cnt in df["label_id"].value_counts().sort_index().items():
        print(f"      - {ID_TO_LABEL[lbl_id]:12s}: {cnt:4d} mau")

    if len(df) < 30 or df["label_id"].nunique() < 2:
        print("[Loi] Can it nhat 30 mau va >= 2 lop nhan khac nhau de huan luyen Audio Edge AI!")
        return

    X = df[FEATURE_COLS]
    y = df["label_id"]
    X_train, X_test, y_train, y_test = train_test_split(
        X, y, test_size=0.2, random_state=42, stratify=y
    )

    model = RandomForestClassifier(
        n_estimators=20,
        max_depth=7,
        min_samples_leaf=2,
        class_weight="balanced",
        random_state=42,
    )
    print("[2/4] Dang huan luyen Random Forest am thanh (20 cay, max_depth=7)...")
    model.fit(X_train, y_train)

    y_pred = model.predict(X_test)
    acc = accuracy_score(y_test, y_pred) * 100.0
    print(f"[3/4] Do chinh xac tap Test ({len(X_test)} mau): {acc:.2f}%\n")

    present_ids = sorted(set(y_test.unique()) | set(y_pred))
    target_names = [ID_TO_LABEL[i] for i in present_ids]
    print(classification_report(y_test, y_pred, labels=present_ids, target_names=target_names, digits=3, zero_division=0))

    MODELS_DIR.mkdir(parents=True, exist_ok=True)
    cm = confusion_matrix(y_test, y_pred, labels=present_ids)
    fig, ax = plt.subplots(figsize=(6.5, 5.5))
    ConfusionMatrixDisplay(confusion_matrix=cm, display_labels=target_names).plot(ax=ax, cmap="Purples", colorbar=False)
    ax.set_title("Audio Edge AI (INMP441) - Confusion Matrix", fontweight="bold")
    plt.xticks(rotation=15)
    plt.tight_layout()
    plt.savefig(CM_IMAGE_PATH, dpi=150)
    plt.close(fig)

    joblib.dump(model, MODEL_JOBLIB_PATH)
    cmodel = emlearn.convert(model, method="inline", dtype="float")
    cmodel.save(file=str(EXPORT_HEADER_PATH), name="audio_model")
    shutil.copy2(EXPORT_HEADER_PATH, FIRMWARE_HEADER_PATH)

    print(f"\n[4/4] Da xuat mo hinh C: {FIRMWARE_HEADER_PATH} ({EXPORT_HEADER_PATH.stat().st_size / 1024:.1f} KB)")
    print(f"      Da luu Confusion Matrix: {CM_IMAGE_PATH}")
    print("[OK]  Hay bam Upload (->) trong VS Code de ESP32-S3 tu dong chay Audio Edge AI!")


if __name__ == "__main__":
    main()
