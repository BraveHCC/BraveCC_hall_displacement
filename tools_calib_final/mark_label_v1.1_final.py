#!/usr/bin/env python3
# -*- coding: utf-8 -*-

"""
从标定位移Excel生成MCU用查表数组（raw_table[]），并以C语言形式打印。
Excel要求至少两列：
- 位移(cm)  (float，如 0.0, 0.1 ... 6.9)
- 原始值(raw) (int，5位数)

用法：
  python mark_label.py
可选参数：
  --sheet "raw_明细"    指定sheet名（不填则自动取第一个sheet）
  --sigma 3.0          离群点剔除阈值（0 表示不剔除）
  --step 0.1           位移步进
  --min_cm 0.0 --max_cm 6.9
  --name raw_table     C数组名
"""

import argparse
import sys
from pathlib import Path

import pandas as pd


def robust_mean(series: pd.Series, sigma: float) -> float:
    """可选 3σ 剔除离群点后再求均值。sigma=0则直接均值。"""
    x = series.dropna().astype(float)
    if len(x) == 0:
        return float("nan")
    if sigma <= 0:
        return float(x.mean())

    mu = float(x.mean())
    sd = float(x.std(ddof=1)) if len(x) > 1 else 0.0
    if sd == 0.0:
        return mu

    keep = x[(x >= mu - sigma * sd) & (x <= mu + sigma * sd)]
    if len(keep) == 0:
        # 极端情况：全被剔除，退回原均值
        return mu
    return float(keep.mean())


def format_c_array(arr, name="raw_table", per_line=10) -> str:
    lines = []
    lines.append(f"// Auto-generated raw lookup table (size={len(arr)})")
    lines.append(f"// raw_table[i] corresponds to position = (min_cm + i*step) cm")
    lines.append(f"static const int32_t {name}[{len(arr)}] = {{")
    for i in range(0, len(arr), per_line):
        chunk = arr[i : i + per_line]
        lines.append("    " + ", ".join(f"{v}" for v in chunk) + ",")
    lines.append("};")
    return "\n".join(lines)


def pick_df_from_read_excel(obj):
    """
    pd.read_excel(sheet_name=None) 会返回 dict[str, DataFrame]
    这里统一成 DataFrame，并打印使用的sheet名。
    """
    if isinstance(obj, dict):
        # 取第一个sheet
        first_sheet = list(obj.keys())[0]
        print(f"[INFO] 未指定sheet，自动使用第一个sheet：{first_sheet}")
        return obj[first_sheet]
    return obj


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--sheet", default=None, help="sheet名/索引，不填则自动取第一个sheet")
    ap.add_argument("--sigma", type=float, default=3.0, help="离群点剔除阈值(σ)，0表示不剔除")
    ap.add_argument("--step", type=float, default=0.1, help="位移步进(cm)")
    ap.add_argument("--min_cm", type=float, default=0.0, help="最小位移(cm)")
    ap.add_argument("--max_cm", type=float, default=6.9, help="最大位移(cm)")
    ap.add_argument("--name", default="raw_table", help="C数组名")
    args = ap.parse_args()

    # ===== 交互式输入 Excel 路径（带循环防呆）=====
    while True:
        excel_path = input("请输入Excel文件路径（例如 ./位移标定_自动拼接_v1.1.xlsx）：\n> ").strip().strip('"')
        if excel_path:
            break
        print("[WARN] 你没有输入路径，请重新输入。")

    xfile = Path(excel_path)
    if not xfile.exists():
        print(f"[ERROR] 文件不存在: {xfile}", file=sys.stderr)
        sys.exit(1)

    # ===== 读Excel（关键修复：兼容 sheet_name=None 返回 dict）=====
    df_obj = pd.read_excel(xfile, sheet_name=args.sheet)
    df = pick_df_from_read_excel(df_obj)

    # ===== 自动识别列名 =====
    disp_col = None
    raw_col = None
    for c in df.columns:
        c_str = str(c)
        if disp_col is None and ("位移" in c_str or "cm" in c_str.lower()):
            disp_col = c
        if raw_col is None and ("raw" in c_str.lower() or "原始" in c_str or "adc" in c_str.lower()):
            raw_col = c

    if disp_col is None or raw_col is None:
        print("[ERROR] 找不到需要的列。请确保包含 '位移(cm)' 和 '原始值(raw)' 两列。", file=sys.stderr)
        print(f"现有列: {list(df.columns)}", file=sys.stderr)
        sys.exit(1)

    df = df[[disp_col, raw_col]].rename(columns={disp_col: "cm", raw_col: "raw"})
    df = df.dropna()
    df["cm"] = df["cm"].astype(float)
    df["raw"] = df["raw"].astype(int)

    # ===== 期望的位移点序列（避免Excel里某些点缺失/排序乱）=====
    n = int(round((args.max_cm - args.min_cm) / args.step)) + 1
    expected = [round(args.min_cm + i * args.step, 10) for i in range(n)]

    # ===== 按位移点聚合均值 =====
    table = []
    missing = []
    counts = []
    for cm in expected:
        s = df.loc[abs(df["cm"] - cm) < 1e-6, "raw"]
        if len(s) == 0:
            missing.append(cm)
            table.append(None)
            counts.append(0)
            continue
        mu = robust_mean(s, args.sigma)
        table.append(int(round(mu)))
        counts.append(int(len(s)))

    # ===== 缺失点补齐（理论上你这份数据不会缺）=====
    if missing:
        print("[WARN] 以下位移点在Excel中缺失数据：", file=sys.stderr)
        print(", ".join(str(m) for m in missing), file=sys.stderr)
        print("[WARN] 仍会输出数组，但缺失位置会用相邻值填充（简单补齐）。", file=sys.stderr)

        for i in range(len(table)):
            if table[i] is None:
                j = i - 1
                while j >= 0 and table[j] is None:
                    j -= 1
                k = i + 1
                while k < len(table) and table[k] is None:
                    k += 1
                if j >= 0 and table[j] is not None:
                    table[i] = table[j]
                elif k < len(table) and table[k] is not None:
                    table[i] = table[k]
                else:
                    table[i] = 0

    # ===== 判断递增/递减方向 =====
    inc = table[-1] > table[0]
    direction = "increasing" if inc else "decreasing"

    # ===== 打印信息 + C数组 =====
    print()
    print("// ===== MCU 标定查表输出 =====")
    print(f"// Source: {xfile.name}" + (f" (sheet={args.sheet})" if args.sheet is not None else ""))
    print(f"// Range: {args.min_cm}..{args.max_cm} cm, step={args.step} cm, points={len(table)}")
    print(f"// Per-point samples (raw counts): min={min(counts)}, max={max(counts)}")
    print(f"// Direction: raw is {direction} with displacement")
    print()
    print(format_c_array(table, name=args.name, per_line=10))
    print()
    print(f"// Helper: direction flag you can use in MCU: inc = {1 if inc else 0}")


if __name__ == "__main__":
    main()

