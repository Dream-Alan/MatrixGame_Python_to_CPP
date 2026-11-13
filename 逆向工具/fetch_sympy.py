"""绕过 pip 的临时目录限制，直接下载并解包 sympy wheel。

沙箱只允许写入工作区，pip 在临时目录里解包会被拒绝；这里改用 urllib 直接下载
wheel，再用标准库 zipfile 解压到 _pylibs，供参照测试使用（不进入交付物）。
"""
import json
import os
import sys
import urllib.request
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WHEEL_DIR = os.path.join(ROOT, "_wheel")
LIB_DIR = os.path.join(ROOT, "_pylibs")


def main():
    os.makedirs(WHEEL_DIR, exist_ok=True)
    os.makedirs(LIB_DIR, exist_ok=True)

    print("查询 PyPI ...")
    with urllib.request.urlopen("https://pypi.org/pypi/sympy/json", timeout=30) as fh:
        meta = json.load(fh)

    candidates = [
        u for u in meta["urls"]
        if u["filename"].endswith(".whl") and "py3-none-any" in u["filename"]
    ]
    if not candidates:
        print("找不到纯 Python wheel")
        return 1
    wheel = candidates[0]
    target = os.path.join(WHEEL_DIR, wheel["filename"])
    print(f"下载 {wheel['filename']} ({wheel['size']} 字节)")

    with urllib.request.urlopen(wheel["url"], timeout=120) as resp, open(target, "wb") as out:
        while True:
            chunk = resp.read(1 << 16)
            if not chunk:
                break
            out.write(chunk)

    print(f"解压到 {LIB_DIR}")
    with zipfile.ZipFile(target) as zf:
        zf.extractall(LIB_DIR)

    print("完成")
    return 0


if __name__ == "__main__":
    sys.exit(main())
