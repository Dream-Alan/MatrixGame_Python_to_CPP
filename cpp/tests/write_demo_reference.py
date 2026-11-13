# -*- coding: utf-8 -*-
"""write_demo_reference.py —— 为演示模式的存档生成 CPython 参照文件

对应原 v1.7 demo_mode.py 里 save_matrix_to_file() 的最后一步：

    with open(path, 'w', encoding='utf-8') as f:
        json.dump(data, f, ensure_ascii=False, indent=2)

C++ 版用 json::Value::dumpIndented(2) 复刻这段输出。为了证明"逐字节相同"，
test_demo.cpp 会在运行时调用本脚本生成参照文件，再把它与本程序写出的
saved_matrices.json 做字节比较（两边都是写死的同一组数据）。

用法（由 test_demo.cpp 调用，也可手工运行）：
    python tests/write_demo_reference.py tests/demo_reference.json

注意：文件必须以 UTF-8 **无 BOM** 写出，并且保持 text 模式默认的
newline 翻译（Windows 上 '\n' -> '\r\n'）——Python 的 json.dump 就是这么做的，
如果这里换成 newline='' 反而会和真实程序不一致。
"""

import json
import os
import sys

# 与 test_demo.cpp 里的 kReferenceName / kReferenceMatrix 完全对应。
# 3 行 × 5 列：故意选非方阵，用来检查超出方阵的灰列也能正确序列化。
REFERENCE_NAME = "demo_non_square"
REFERENCE_MATRIX = [
    ["1", "2", "3", "4", "5"],
    ["-1/2", "0", "7", "-8", "9"],
    ["2*a + 1", "-b/3", "0", "1", "-1"],
]


def build_data():
    """构造 save_matrix_to_file() 写出的那种列表（含两个同名之外的条目）"""
    data = [
        {
            "name": "alpha",
            "rows": 2,
            "cols": 2,
            "matrix": [["1", "0"], ["0", "1"]],
        },
        {
            "name": REFERENCE_NAME,
            "rows": 3,
            "cols": 5,
            "matrix": REFERENCE_MATRIX,
        },
        {
            "name": "符号测试",
            "rows": 1,
            "cols": 1,
            "matrix": [["a + 1"]],
        },
    ]
    return data


def main():
    out_path = sys.argv[1] if len(sys.argv) > 1 else "demo_reference.json"
    out_dir = os.path.dirname(os.path.abspath(out_path))
    if out_dir and not os.path.isdir(out_dir):
        os.makedirs(out_dir)
    with open(out_path, "w", encoding="utf-8") as f:
        json.dump(build_data(), f, ensure_ascii=False, indent=2)
    sys.stdout.write("wrote %s (%d bytes)\n" % (out_path, os.path.getsize(out_path)))


if __name__ == "__main__":
    main()
