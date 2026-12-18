"""
Giai doan 2 - Lam sach du lieu, Gan nhan & Phan tich Dataset
Doc du lieu tho tu:   AI_Training/data/raw/sensor_data.csv
Xuat du lieu sach ra: AI_Training/data/processed/training_data.csv
Ve bieu do phan tich: AI_Training/data/processed/data_overview.png

Cach chay (tu thu muc goc cua du an):
    python AI_Training/preprocessing/clean_data.py
"""

from pathlib import Path
import pandas as pd
import matplotlib

# Dung backend Agg de luu anh bieu do truc tiep ma khong bi treo cua so
matplotlib.use("Agg")
import matplotlib.pyplot as plt

BASE_DIR = Path(__file__).resolve().parents[1]
RAW_DATA_PATH = BASE_DIR / "data" / "raw" / "sensor_data.csv"
PROCESSED_DATA_PATH = BASE_DIR / "data" / "processed" / "training_data.csv"
CHART_OUTPUT_PATH = BASE_DIR / "data" / "processed" / "data_overview.png"

VALID_LABELS = {"comfortable", "slightly_uncomfortable", "uncomfortable"}


def rule_based_label(row: pd.Series) -> str:
    """
    Cach A - Gan nhan tham chieu theo quy uoc (Rule-based labeling).
    Neu dong da co nhan thu cong hop le (Cach B - Human labeling) thi giu nguyen.
    """
    existing = str(row.get("label", "")).strip().lower()
    if existing in VALID_LABELS:
        return existing

    temp = float(row["temperature"])
    hum = float(row["humidity"])

    # 1. Vung thoai mai (nhiet do mat me, do am vua phai)
    if 20.0 <= temp <= 27.0 and 40.0 <= hum <= 73.0:
        return "comfortable"

    # 2. Vung kho chiu (qua nong/lanh hoac qua am/kho)
    if temp <= 17.0 or temp > 30.0 or hum < 30.0 or hum > 80.0:
        return "uncomfortable"

    # 3. Vung chuyen tiep (hoi nong/lanh hoac hoi am/kho)
    return "slightly_uncomfortable"


def clean_and_label(df: pd.DataFrame) -> pd.DataFrame:
    raw_count = len(df)
    print(f"[1/4] Doc du lieu tho: {raw_count} dong")

    # Ep kieu so cho cac cot dac trung (gia tri loi chuoi se thanh NaN)
    numeric_cols = ["temperature", "humidity", "light_level", "ir_detected"]
    for col in numeric_cols:
        df[col] = pd.to_numeric(df[col], errors="coerce")

    # Loai bo dong bi thieu gia tri (NaN)
    df = df.dropna(subset=numeric_cols).copy()

    # Loai bo gia tri ngoai nguong vat ly (Outliers)
    valid_mask = (
        df["temperature"].between(-10.0, 60.0)
        & df["humidity"].between(0.0, 100.0)
        & df["light_level"].between(0, 4095)
        & df["ir_detected"].isin([0, 1])
    )
    df = df[valid_mask].copy()

    # Loai bo cac dong trung timestamp
    if "timestamp" in df.columns:
        df = df.drop_duplicates(subset=["timestamp"], keep="first").copy()

    df["light_level"] = df["light_level"].astype(int)
    df["ir_detected"] = df["ir_detected"].astype(int)

    dropped = raw_count - len(df)
    print(f"[2/4] Lam sach xong: con {len(df)} dong hop le (da loai {dropped} dong loi/trung)")

    if df.empty:
        return df

    # Gan nhan
    df["label"] = df.apply(rule_based_label, axis=1)
    print("[3/4] Thong ke so luong mau theo tung nhan (Class Balance):")
    counts = df["label"].value_counts()
    for label_name, cnt in counts.items():
        pct = (cnt / len(df)) * 100.0
        print(f"      - {label_name:24s}: {cnt:4d} mau ({pct:5.1f}%)")

    # Canh bao neu du lieu con qua it hoac thieu lop nhan
    if len(df) < 100:
        print(
            "\n[Luu y] So luong mau hien tai con it (< 100). "
            "Ban van co the xem quy trinh, nhung de AI hoc tot o Giai doan 3 "
            "nen thu thap them o nhieu thoi diem (sang/trua/toi, bat/tat den, nong/mat)."
        )
    if len(counts) < 2:
        print(
            "[Canh bao] Hien tai tat ca du lieu chi roi vao 1 nhan duy nhat! "
            "AI can it nhat 2-3 loai nhan khac nhau de hoc phan biet."
        )

    return df


def save_overview_chart(df: pd.DataFrame) -> None:
    if df.empty:
        return

    color_map = {
        "comfortable": "#2ecc71",
        "slightly_uncomfortable": "#f39c12",
        "uncomfortable": "#e74c3c",
    }

    fig, axes = plt.subplots(1, 3, figsize=(15, 4.5))
    fig.suptitle("Smart Room Dataset Overview (Giai doan 2)", fontsize=13, fontweight="bold")

    # Bieu do 1: Nhiet do vs Do am theo nhan
    ax1 = axes[0]
    for label_name, group in df.groupby("label"):
        ax1.scatter(
            group["temperature"],
            group["humidity"],
            label=label_name,
            color=color_map.get(label_name, "#3498db"),
            alpha=0.8,
            edgecolors="black",
            linewidths=0.4,
        )
    ax1.set_title("Nhiet do vs Do am")
    ax1.set_xlabel("Temperature (C)")
    ax1.set_ylabel("Humidity (%)")
    ax1.grid(True, linestyle="--", alpha=0.4)
    ax1.legend(fontsize=8)

    # Bieu do 2: Phan bo anh sang (LDR ADC)
    ax2 = axes[1]
    ax2.hist(df["light_level"], bins=20, color="#3498db", edgecolor="black", alpha=0.75)
    ax2.set_title("Phan bo Anh sang (LDR ADC)")
    ax2.set_xlabel("Light Level (0 - 4095)")
    ax2.set_ylabel("So mau")
    ax2.grid(True, linestyle="--", alpha=0.4)

    # Bieu do 3: So luong mau theo nhan
    ax3 = axes[2]
    counts = df["label"].value_counts()
    bar_colors = [color_map.get(lbl, "#95a5a6") for lbl in counts.index]
    ax3.bar(counts.index, counts.values, color=bar_colors, edgecolor="black")
    ax3.set_title("Can bang nhan (Class Balance)")
    ax3.set_ylabel("So mau")
    ax3.tick_params(axis="x", rotation=15)
    ax3.grid(True, axis="y", linestyle="--", alpha=0.4)

    plt.tight_layout()
    CHART_OUTPUT_PATH.parent.mkdir(parents=True, exist_ok=True)
    plt.savefig(CHART_OUTPUT_PATH, dpi=150)
    plt.close(fig)
    print(f"[4/4] Da luu bieu do phan tich tai: {CHART_OUTPUT_PATH}")


def main() -> None:
    if not RAW_DATA_PATH.exists():
        print(f"[Loi] Khong tim thay file du lieu tho: {RAW_DATA_PATH}")
        return

    df_raw = pd.read_csv(RAW_DATA_PATH)
    df_clean = clean_and_label(df_raw)

    if df_clean.empty:
        print("[Loi] Khong co dong du lieu hop le nao sau khi lam sach!")
        return

    PROCESSED_DATA_PATH.parent.mkdir(parents=True, exist_ok=True)
    df_clean.to_csv(PROCESSED_DATA_PATH, index=False, encoding="utf-8")
    print(f"[OK]  Da xuat Dataset sach tai:   {PROCESSED_DATA_PATH}")

    save_overview_chart(df_clean)


if __name__ == "__main__":
    main()
