# -*- coding: utf-8 -*-
# =============================================================================
#  compare_help.py —— 把 C++ 导出的帮助文本与 Python 参照文本逐字节比较
# -----------------------------------------------------------------------------
#  输入 a：cpp/build/help_dump.txt，由 cpp/tests/test_help.cpp 生成
#          （即 help_texts.cpp 里的五份 LR"HELP(...)HELP" 经 UTF-8 编码后的字节）
#  输入 b：cpp/tests/help_reference.py 里的 HELP_TEXTS，
#          按 Python 原程序的规则 .strip() 之后重新编码成 UTF-8
#
#  两边都只允许"首尾空白被去掉"这一处差异（Python 原版 show_help 就是这么做的），
#  正文内部一个空格都不能差。任何不一致都会打印出错字符的行号、列号、
#  码位（U+XXXX），因为这些说明里全角/半角引号、•、→、↺、⚙️、×、≥
#  肉眼几乎分不出来。
#
#  用法：
#      python tests/compare_help.py [help_dump.txt] [help_reference.py]
#  退出码：0 = 完全一致，1 = 有差异，2 = 文件/解析错误
# =============================================================================
import hashlib
import io
import os
import sys

MARKER = "=== %s ===\n"


def load_reference(path):
    """读取 help_reference.py 并取出 HELP_TEXTS / HELP_ORDER。

    显式用 utf-8-sig 读取再 exec，避免 Windows 上 Python 按 GBK 解码出错。
    """
    with io.open(path, "r", encoding="utf-8-sig") as handle:
        source = handle.read()
    namespace = {"__name__": "help_reference", "__file__": os.path.abspath(path)}
    exec(compile(source, path, "exec"), namespace)
    if "HELP_TEXTS" not in namespace or "HELP_ORDER" not in namespace:
        raise RuntimeError("%s 里缺少 HELP_TEXTS / HELP_ORDER" % path)
    return namespace["HELP_TEXTS"], namespace["HELP_ORDER"]


def render(help_texts, order):
    """按 test_help.cpp 的格式渲染出参照 dump（UTF-8 字节，行尾 LF）。"""
    out = io.BytesIO()
    for key in order:
        # 对应 Python 原程序显示前的 .strip()
        body = help_texts[key].strip()
        out.write((MARKER % key).encode("utf-8"))
        out.write(body.encode("utf-8"))
        out.write(b"\n=====LAG-HELP-SEPARATOR=====\n")
    return out.getvalue()


def describe(data, offset):
    """把某个字节偏移解释成 行/列/字符，方便定位差异。"""
    line = data.count(b"\n", 0, offset) + 1
    line_start = data.rfind(b"\n", 0, offset) + 1
    char_index = len(data[:offset].decode("utf-8", "replace"))
    char = data[offset:].decode("utf-8", "replace")[:1] or "<EOF>"
    return line, char_index + 1, char, ord(char) if char != "<EOF>" else -1


def main(argv):
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    dump_path = argv[1] if len(argv) > 1 else os.path.join(root, "build", "help_dump.txt")
    ref_path = argv[2] if len(argv) > 2 else os.path.join(root, "tests", "help_reference.py")

    with open(dump_path, "rb") as handle:
        dump = handle.read()

    try:
        help_texts, order = load_reference(ref_path)
    except Exception as exc:                       # noqa: BLE001 - 诊断脚本
        print("[ERROR] 解析参照文本失败: %s" % exc)
        return 2

    expected = render(help_texts, order)

    print("C++ dump   : %s (%d bytes)" % (dump_path, len(dump)))
    print("Python ref : %s (%d bytes, keys=%s)" % (ref_path, len(expected), ",".join(order)))

    if dump == expected:
        print("[OK] 五份帮助文本逐字节完全一致（仅允许 Python 侧的 strip()）。")
        print("     SHA-256 = %s" % hashlib.sha256(dump).hexdigest().upper())
        for key in order:
            print("     %-9s %6d chars" % (key, len(help_texts[key].strip())))
        return 0

    # ---- 有差异：定位第一处 ----
    limit = min(len(dump), len(expected))
    offset = next((i for i in range(limit) if dump[i] != expected[i]), limit)
    print("[FAIL] 内容不一致：dump %d 字节，ref %d 字节" % (len(dump), len(expected)))
    print("       第一处差异在第 %d 字节" % offset)
    for label, data in (("C++   ", dump), ("Python", expected)):
        if offset < len(data):
            line, col, char, code = describe(data, offset)
            print("       %s 行 %d 第 %d 字符 %r (U+%04X)" % (label, line, col, char, code))
        else:
            print("       %s 在这里已经结束" % label)
    print("       C++   上下文: %r" % dump[max(0, offset - 40):offset + 40].decode("utf-8", "replace"))
    print("       Python上下文: %r" % expected[max(0, offset - 40):offset + 40].decode("utf-8", "replace"))
    return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
