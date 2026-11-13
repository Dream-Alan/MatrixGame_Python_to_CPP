# -*- coding: utf-8 -*-
"""端到端验证：用 Python 原版程序的方式写出 game_progress.json，
再用 C++ 的 json 模块读它、改它、写回，验证两边能共用同一个文件。

这个脚本回答的是最实际的问题：
    「把 Python 版换成 C++ 版，原来的存档还能不能读？C++ 写回去的 Python 还能不能读？」

先用 C++ 编译器把小工具编好（在 PowerShell 里执行这一整行）：
    g++ -std=c++17 -Wall -Wextra -Icpp/include -o cpp/build/test_json_roundtrip.exe cpp/tests/test_json_roundtrip.cpp cpp/src/json.cpp -static
然后（工作目录 = 仓库根）：
    python cpp/tests/roundtrip_progress.py

说明：本脚本刻意不自己调用 g++。某些受限环境（例如带文件沙箱的 DSH 会话）
不允许 Python 派生的子进程写文件，g++ 会静默地以退出码 1 失败，反而更难排查；
把编译步骤交给使用者，脚本只负责读文件、比对和报错，行为更确定。
"""

import json
import os
import subprocess
import sys

ROOT = os.getcwd()
OUT_DIR = os.path.join(ROOT, 'cpp', 'build', 'out')
PATH = os.path.join(OUT_DIR, 'game_progress.json')
CPP_EXE = os.path.join(ROOT, 'cpp', 'build', 'test_json_roundtrip.exe')


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    if not os.path.exists(CPP_EXE):
        print('找不到 %s\n请先在 PowerShell 里编译（见本文件头部注释）。' % CPP_EXE)
        return 2

    # ---- 1) Python 按原版 main.py 的写法生成存档 ----------------------------
    # 注意：原版是 open(path, 'w', encoding='utf-8')，Windows 文本模式会把
    # '\n' 翻译成 '\r\n'。json.dump 本身不写换行，所以文件末尾没有换行符。
    progress = {'mode1': 3, 'mode2': 40}
    with open(PATH, 'w', encoding='utf-8') as f:
        json.dump(progress, f)
    with open(PATH, 'rb') as f:
        original = f.read()
    print('Python 写出的存档：%r' % original)

    # ---- 2) C++ 读它、改值、写回 -------------------------------------------
    result = subprocess.run([CPP_EXE, PATH], cwd=ROOT, capture_output=True)
    if result.returncode != 0:
        print('C++ 工具执行失败：%s' % result.stderr.decode('utf-8', 'replace'))
        return 2
    print(result.stdout.decode('utf-8', 'replace').strip())

    with open(PATH, 'rb') as f:
        rewritten = f.read()
    print('C++ 写回的存档  ：%r' % rewritten)

    # ---- 3) Python 能不能读懂 C++ 写回的文件 -------------------------------
    with open(PATH, 'r', encoding='utf-8') as f:
        loaded = json.load(f)
    print('Python 读回的内容：%r' % (loaded,))

    # ---- 4) C++ 写回的字节是否与「同样数据用 Python 写」完全一致 -------------
    # 这是共用数据文件的关键：换了实现，文件内容不应该有任何变化。
    expected = json.dumps({'mode1': 4, 'mode2': 41}, separators=(', ', ': '))
    ok_value = loaded == {'mode1': 4, 'mode2': 41}
    ok_bytes = rewritten == expected.encode('utf-8')
    print('-' * 74)
    print('C++ 写回的值与预期一致：%s' % ('是' if ok_value else '否'))
    print('C++ 写回的字节与 Python 逐字节一致：%s'
          % ('是' if ok_bytes else '否（%r != %r）' % (rewritten, expected)))
    return 0 if (ok_value and ok_bytes) else 1


if __name__ == '__main__':
    sys.exit(main())
