# -*- coding: utf-8 -*-
"""生成随机 JSON 语料，供 C++ 侧做「解析 + 重新序列化」的往返对照。

用法（工作目录 = 仓库根）：
    python cpp/tests/gen_fuzz_json.py [行数]

生成 cpp/build/out/fuzz.jsonl，每行是一条 JSON 文本（紧凑形式），
行内不含真正的换行符（换行都写成 \\n 转义），所以可以一行一条地读。
配套的 cpp/tests/test_json_fuzz.cpp 会：
    1) 按行读入并 parse()；
    2) dump() 的结果必须与整行逐字节相同；
    3) dumpIndented(0/1/2/4) 的结果必须与 Python 用
       json.dumps(obj, ensure_ascii=False, indent=n) 生成的期望值逐字节相同
       （期望值放在 fuzz_expect.jsonl，同样是每行一条）。

随机数只生成整数、以及能被 double 精确表示的有限小数（.5 / .25 / .125），
这样 Python 与 C++ 的浮点输出规则不会产生歧义 —— 本项目的数值本来就全是
整数，这里只是顺带覆盖一下小数路径。
"""

import json
import os
import random
import sys

OUT_DIR = os.path.join(os.getcwd(), 'cpp', 'build', 'out')
FUZZ_FILE = os.path.join(OUT_DIR, 'fuzz.jsonl')
EXPECT_FILE = os.path.join(OUT_DIR, 'fuzz_expect.jsonl')

# 故意混入容易出错的内容：中文、控制字符、需要转义的引号反斜杠、代理对、
# 空容器、空字符串、长键名、非 BMP 字符。
KEYS = ['mode1', 'mode2', 'settings', 'fullscreen', 'show_border', 'matrix',
        'rows', 'cols', 'name', '带"引号"的键', 'tab\tkey', '', '中', '🌰',
        'a/b', 'back\\slash', 'new\nline']

STRINGS = ['', 'x', '测试', '中文与 ASCII 混排', 'quote:"q"', 'back\\slash',
           'tab\there', 'nl\nhere', 'cr\rhere', 'ctrl\x01\x1f', '🌰 栗子',
           ' leading and trailing ', 'a/b', '\u00e9\u4e2d\u6587', '\\', '"',
           '\x00nul', '很长的字符串' * 30]

INDENTS = (0, 1, 2, 4)


def random_number(rng):
    kind = rng.random()
    if kind < 0.6:
        return rng.randint(-2 ** 62, 2 ** 62)
    if kind < 0.8:
        return rng.randint(-1000, 1000)
    # 浮点一律用「非整数值」：
    # Python 的 json 会把 1.0 写成 "1.0"，而任务约定 C++ 侧「整数值的 double
    # 按整数输出」写成 "1"，这一处按设计就是不同的（本项目的数值全部来自 int）。
    # 如果语料里放整数值的浮点，就会淹没真正需要盯的差异，所以这里规避掉。
    return rng.choice([0.5, -0.5, 1.25, 2.5, 100.75, -3.125, 0.0625, -0.03125])


def random_scalar(rng, depth):
    kind = rng.random()
    if kind < 0.25:
        return random_number(rng)
    if kind < 0.55:
        return rng.choice(STRINGS)
    if kind < 0.7:
        return rng.choice([True, False])
    if kind < 0.8:
        return None
    # 嵌套结构，深度受控
    if depth >= 4:
        return rng.choice(STRINGS)
    if kind < 0.92:
        return [random_value(rng, depth + 1) for _ in range(rng.randint(0, 4))]
    return {rng.choice(KEYS): random_value(rng, depth + 1)
            for _ in range(rng.randint(0, 4))}


def random_value(rng, depth=0):
    if depth >= 4:
        return random_scalar(rng, depth)
    kind = rng.random()
    if kind < 0.3:
        return [random_value(rng, depth + 1) for _ in range(rng.randint(0, 6))]
    if kind < 0.6:
        # dict 的键可能重复（后面的覆盖前面的），这正是要测的「重复键」语义
        items = [(rng.choice(KEYS), random_value(rng, depth + 1))
                 for _ in range(rng.randint(0, 6))]
        return dict(items)
    return random_scalar(rng, depth)


def main():
    lines = int(sys.argv[1]) if len(sys.argv) > 1 else 300
    rng = random.Random(20240607)          # 固定种子，保证结果可复现
    os.makedirs(OUT_DIR, exist_ok=True)

    with open(FUZZ_FILE, 'w', encoding='utf-8', newline='') as fz, \
            open(EXPECT_FILE, 'w', encoding='utf-8', newline='') as ex:
        for _ in range(lines):
            value = random_value(rng)
            compact = json.dumps(value)
            assert '\n' not in compact, '紧凑输出不应该含真正的换行'
            fz.write(compact + '\n')
            # 期望值：一条记录以 \x1e 开头，四种缩进宽度用 \x1f 分隔。
            # 缩进输出里有真正的换行，所以不能按行读；用这两个控制字符分段，
            # 它们永远不可能出现在 JSON 文本本身里（都会被转义）。
            parts = [json.dumps(value, ensure_ascii=False, indent=n)
                     for n in INDENTS]
            ex.write('\x1e' + '\x1f'.join(parts))

    print('已生成 %d 条随机用例：' % lines)
    print('  ' + FUZZ_FILE)
    print('  ' + EXPECT_FILE)
    return 0


if __name__ == '__main__':
    sys.exit(main())
