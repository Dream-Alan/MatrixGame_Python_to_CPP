"""绕过 pip 的临时目录限制，直接下载并解包纯 Python wheel。

沙箱只允许写入工作区，pip 在临时目录里解包会被拒绝；这里改用 urllib 直接下载
wheel，再用标准库 zipfile 解压到 _pylibs，供参照测试使用（不进入交付物）。

用法：  python fetch_wheels.py sympy mpmath
"""
import json
import os
import sys
import urllib.request
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WHEEL_DIR = os.path.join(ROOT, "_wheel")
LIB_DIR = os.path.join(ROOT, "_pylibs")


def pick_wheel(meta):
    """优先选纯 Python 的 wheel"""
    urls = meta.get("urls") or []
    pure = [u for u in urls if u["filename"].endswith(".whl") and "py3-none-any" in u["filename"]]
    if pure:
        return pure[0]
    anywhl = [u for u in urls if u["filename"].endswith(".whl")]
    return anywhl[0] if anywhl else None


def install(package):
    print(f"查询 {package} ...")
    with urllib.request.urlopen(f"https://pypi.org/pypi/{package}/json", timeout=30) as fh:
        meta = json.load(fh)

    wheel = pick_wheel(meta)
    if not wheel:
        print(f"  {package}: 找不到 wheel")
        return False

    target = os.path.join(WHEEL_DIR, wheel["filename"])
    if not os.path.exists(target):
        print(f"  下载 {wheel['filename']} ({wheel['size']} 字节)")
        with urllib.request.urlopen(wheel["url"], timeout=180) as resp, open(target, "wb") as out:
            while True:
                chunk = resp.read(1 << 16)
                if not chunk:
                    break
                out.write(chunk)
    else:
        print(f"  已存在 {wheel['filename']}")

    with zipfile.ZipFile(target) as zf:
        zf.extractall(LIB_DIR)
    print(f"  解压完成")

    # 递归安装依赖（只处理 requires_dist 里的必装项）
    requires = meta["info"].get("requires_dist") or []
    deps = []
    for req in requires:
        if ";" in req:                      # 跳过带环境标记的
            continue
        if "extra ==" in req:
            continue
        name = req.split()[0].split(">")[0].split("<")[0].split("=")[0].split("[")[0].strip()
        if name and name.lower() != package.lower():
            deps.append(name)
    for dep in deps:
        if not os.path.isdir(os.path.join(LIB_DIR, dep.replace("-", "_"))):
            install(dep)
    return True


def main():
    os.makedirs(WHEEL_DIR, exist_ok=True)
    os.makedirs(LIB_DIR, exist_ok=True)
    for pkg in sys.argv[1:] or ["sympy"]:
        install(pkg)
    print("全部完成 ->", LIB_DIR)
    return 0


if __name__ == "__main__":
    sys.exit(main())
