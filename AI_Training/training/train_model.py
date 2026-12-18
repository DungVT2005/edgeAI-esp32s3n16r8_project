"""
Giai doan 3 - Huan luyen mo hinh Random Forest Classifier
Doc du lieu sach tu:  AI_Training/data/processed/training_data.csv
Luu mo hinh tai:      AI_Training/models/random_forest.joblib
Luu tap kiem tra tai: AI_Training/models/test_split.csv

Cach chay (tu thu muc goc cua du an):
    python AI_Training/training/train_model.py
"""

from pathlib import Path
import joblib
import pandas as pd
from sklearn.ensemble import RandomForestClassifier
from sklearn.model_selection import train_test_split

BASE_DIR = Path(__file__).resolve().parents[1]
PROCESSED_DATA_PATH = BASE_DIR / "data" / "processed" / "training_data.csv"
MODELS_DIR = BASE_DIR / "models"
MODEL_PATH = MODELS_DIR / "random_forest.joblib"
TEST_SPLIT_PATH = MODELS_DIR / "test_split.csv"

# Thu tu Feature CO DINH (phai khop 100% voi code C++ tren ESP32-S3)
FEATURE_COLS = ["temperature", "humidity", "light_level", "ir_detected"]

# Anh xa nhan CO DINH khop voi enum RoomState trong include/AiModel.h
LABEL_TO_ID = {
    "comfortable": 0,
    "slightly_uncomfortable": 1,
    "uncomfortable": 2,
}
ID_TO_LABEL = {v: k for k, v in LABEL_TO_ID.items()}


def split_dataset(df: pd.DataFrame):
    """
    Uu tien chia theo thu tu thoi gian (80% dau de hoc, 20% cuoi de thi)
    nham tranh ro ri du lieu (data leakage).
    Neu 20% cuoi khong chua du cac lop nhan (do thu trong 1 phien ngan),
    tu dong chuyen sang stratified split va in canh bao de ban biet.
    """
    all_classes = set(df["label_id"].unique())
    split_idx = int(len(df) * 0.8)

    train_chrono = df.iloc[:split_idx].copy()
    test_chrono = df.iloc[split_idx:].copy()

    has_all_classes = (
        set(train_chrono["label_id"].unique()) == all_classes
        and set(test_chrono["label_id"].unique()) == all_classes
    )
    # Kiem tra xem 20% cuoi co chua dai nhiet do/do am hoan toan moi chua tung co trong 80% dau khong
    temp_shift = (
        test_chrono["temperature"].min() < train_chrono["temperature"].min() - 2.0
        or test_chrono["temperature"].max() > train_chrono["temperature"].max() + 2.0
    )
    hum_shift = (
        test_chrono["humidity"].min() < train_chrono["humidity"].min() - 10.0
        or test_chrono["humidity"].max() > train_chrono["humidity"].max() + 10.0
    )

    if has_all_classes and not temp_shift and not hum_shift:
        print("[Split] Dung chia theo thoi gian (80% dau Train / 20% cuoi Test) - Chong ro ri du lieu.")
        return train_chrono, test_chrono

    if temp_shift or hum_shift:
        print(
            "[Split] Phat hien dieu kien moi (vi du: mau lanh/kho) chi nam o 20% cuoi!\n"
            "        Chuyen sang Stratified Split de ca Train va Test deu co du mau lanh, mat, nong/am."
        )
    else:
        print(
            "[Split] Luu y: 20% cuoi chua du ca 3 lop nhan (do thu trong 1 phien test ngan).\n"
            "        Tam dung Stratified Split (chia deu ty le cac nhan vao 80% Train / 20% Test)."
        )
    train_df, test_df = train_test_split(
        df,
        test_size=0.2,
        random_state=42,
        stratify=df["label_id"],
    )
    return train_df.copy(), test_df.copy()


def main() -> None:
    if not PROCESSED_DATA_PATH.exists():
        print(f"[Loi] Khong tim thay {PROCESSED_DATA_PATH}. Hay chay clean_data.py truoc!")
        return

    df = pd.read_csv(PROCESSED_DATA_PATH)
    df["label_id"] = df["label"].map(LABEL_TO_ID)
    df = df.dropna(subset=FEATURE_COLS + ["label_id"]).copy()
    df["label_id"] = df["label_id"].astype(int)

    if len(df) < 20 or df["label_id"].nunique() < 2:
        print("[Loi] Dataset qua it (<20 dong) hoac chi co 1 lop nhan. Can thu them du lieu!")
        return

    print(f"[1/4] Tai Dataset sach: {len(df)} mau, {df['label_id'].nunique()} lop nhan.")
    train_df, test_df = split_dataset(df)
    print(f"[2/4] Tap Train (de AI hoc): {len(train_df)} mau | Tap Test (de cham diem): {len(test_df)} mau")

    X_train = train_df[FEATURE_COLS]
    y_train = train_df["label_id"]

    # Cau hinh Random Forest gon nhe de chay muot tren ESP32-S3 (Giai doan 4)
    # class_weight="balanced" giup AI khong bo quen cac nhan it mau hon (nhu comfortable/uncomfortable)
    model = RandomForestClassifier(
        n_estimators=15,
        max_depth=6,
        min_samples_leaf=2,
        class_weight="balanced",
        random_state=42,
    )

    print("[3/4] Dang huan luyen Random Forest (15 cay quyet dinh, do sau toi da 6)...")
    model.fit(X_train, y_train)

    train_acc = model.score(X_train, y_train) * 100.0
    test_acc = model.score(test_df[FEATURE_COLS], test_df["label_id"]) * 100.0
    print(f"      -> Do chinh xac tren tap Train: {train_acc:.2f}%")
    print(f"      -> Do chinh xac tren tap Test:  {test_acc:.2f}%")

    # Hien thi muc do quan trong cua tung cam bien (Feature Importance)
    print("\n[Thong tin] Muc do quan trong cua tung cam bien khi AI du doan:")
    for col, imp in zip(FEATURE_COLS, model.feature_importances_):
        print(f"      - {col:14s}: {imp * 100:5.1f}%")

    MODELS_DIR.mkdir(parents=True, exist_ok=True)
    joblib.dump(model, MODEL_PATH)
    test_df.to_csv(TEST_SPLIT_PATH, index=False, encoding="utf-8")

    print(f"\n[4/4] Da luu mo hinh tai:     {MODEL_PATH}")
    print(f"      Da luu tap Test tai:    {TEST_SPLIT_PATH}")
    print("      -> Tiep theo hay chay:  python AI_Training/training/evaluate_model.py")


if __name__ == "__main__":
    main()
