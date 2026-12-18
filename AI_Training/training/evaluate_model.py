"""
Giai doan 3 - Danh gia mo hinh Random Forest
Doc mo hinh tai:      AI_Training/models/random_forest.joblib
Doc tap kiem tra tai: AI_Training/models/test_split.csv
Luu bieu do tai:      AI_Training/models/confusion_matrix.png

Cach chay (tu thu muc goc cua du an):
    python AI_Training/training/evaluate_model.py
"""

from pathlib import Path
import joblib
import matplotlib
import pandas as pd
from sklearn.metrics import (
    ConfusionMatrixDisplay,
    accuracy_score,
    classification_report,
    confusion_matrix,
)

matplotlib.use("Agg")
import matplotlib.pyplot as plt

BASE_DIR = Path(__file__).resolve().parents[1]
MODELS_DIR = BASE_DIR / "models"
MODEL_PATH = MODELS_DIR / "random_forest.joblib"
TEST_SPLIT_PATH = MODELS_DIR / "test_split.csv"
CM_IMAGE_PATH = MODELS_DIR / "confusion_matrix.png"

FEATURE_COLS = ["temperature", "humidity", "light_level", "ir_detected"]
ID_TO_LABEL = {
    0: "comfortable",
    1: "slightly_uncomfortable",
    2: "uncomfortable",
}


def main() -> None:
    if not MODEL_PATH.exists() or not TEST_SPLIT_PATH.exists():
        print("[Loi] Chua co mo hinh hoac tap Test! Hay chay train_model.py truoc.")
        return

    model = joblib.load(MODEL_PATH)
    test_df = pd.read_csv(TEST_SPLIT_PATH)

    X_test = test_df[FEATURE_COLS]
    y_true = test_df["label_id"].astype(int)
    y_pred = model.predict(X_test)

    acc = accuracy_score(y_true, y_pred) * 100.0
    print("====================================================")
    print("       KET QUA DANH GIA MO HINH (GIAI DOAN 3)       ")
    print("====================================================")
    print(f"Tong so mau kiem tra (Test): {len(test_df)}")
    print(f"Do chinh xac tong the (Accuracy): {acc:.2f}%\n")

    present_ids = sorted(set(y_true.unique()) | set(y_pred))
    target_names = [ID_TO_LABEL[i] for i in present_ids]

    print("Bao cao chi tiet theo tung nhan (Precision / Recall / F1-score):")
    print(
        classification_report(
            y_true,
            y_pred,
            labels=present_ids,
            target_names=target_names,
            digits=3,
            zero_division=0,
        )
    )

    # Ve va luu Confusion Matrix (Ma tran nham lan)
    cm = confusion_matrix(y_true, y_pred, labels=present_ids)
    fig, ax = plt.subplots(figsize=(6.5, 5.5))
    disp = ConfusionMatrixDisplay(confusion_matrix=cm, display_labels=target_names)
    disp.plot(ax=ax, cmap="Blues", colorbar=False)
    ax.set_title("Confusion Matrix - Random Forest (Test Set)", fontweight="bold")
    plt.xticks(rotation=15)
    plt.tight_layout()
    plt.savefig(CM_IMAGE_PATH, dpi=150)
    plt.close(fig)

    print(f"[OK] Da luu bieu do Confusion Matrix tai: {CM_IMAGE_PATH}")
    print("     (Mo file nay trong VS Code de xem AI du doan dung/nham o lop nao)")


if __name__ == "__main__":
    main()
