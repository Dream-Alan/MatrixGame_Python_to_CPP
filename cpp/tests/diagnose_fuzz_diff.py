# -*- coding: utf-8 -*-
"""诊断脚本：对随机语料里「C++ 与 Python 输出不一致」的用例做语义级比对。

逐字节比较只能告诉我们「这里不一样」，但当差异是 1 与 1.0、或者重复键的取值
不同时，光看字节很费劲。这里改用 json.loads 做语义比对，把真正的差异类别
（浮点整数值、重复键、未知的数值格式……）统计出来，便于判断哪些是必须修的
bug、哪些是任务约定下可以接受的偏差。
"""

import json
import os
import sys

ROOT = os.getcwd()
FUZZ = os.path.join(ROOT, 'cpp', 'build', 'out', 'fuzz.jsonl')

# C++ 侧把 dump()/dumpIndented() 的结果写到这个文件：每条记录以 \x1e 开头，
# 四个缩进宽度用 \x1f 分隔（与 gen_fuzz_json.py 的期望文件同格式）
CPP_OUT = os.path.join(ROOT, 'cpp', 'build', 'out', 'cpp_fuzz_out.jsonl')
EXPECT = os.path.join(ROOT, 'cpp', 'build', 'out', 'fuzz_expect.jsonl')
INDENTS = (0, 1, 2, 4)


def load_records(path):
    with open(path, 'r', encoding='utf-8', newline='') as f:
        blob = f.read()
    records = [r for r in blob.split('\x1e') if r != '']
    return [r.split('\x1f') for r in records]


def walk(a, b, path, diffs):
    """递归比较两个已解码的 JSON 值，把差异按类别记下来。"""
    if isinstance(a, dict) and isinstance(b, dict):
        if list(a.keys()) != list(b.keys()):
            diffs.append(('键不同', path, list(a.keys()), list(b.keys())))
            return
        for key in a:
            walk(a[key], b[key], '%s[%r]' % (path, key), diffs)
        return
    if isinstance(a, list) and isinstance(b, list):
        if len(a) != len(b):
            diffs.append(('长度不同', path, len(a), len(b)))
            return
        for i, (x, y) in enumerate(zip(a, b)):
            walk(x, y, '%s[%d]' % (path, i), diffs)
        return
    if type(a) is not type(b):
        diffs.append(('类型不同', path, type(a).__name__, type(b).__name__))
        return
    if a != b:
        diffs.append(('值不同', path, a, b))


def main():
    if not os.path.exists(CPP_OUT):
        print('缺少 %s（先用 cpp/build/test_json_fuzz.exe --dump 生成）' % CPP_OUT)
        return 2
    if not os.path.exists(FUZZ):
        print('缺少 %s（先运行 gen_fuzz_json.py）' % FUZZ)
        return 2

    with open(FUZZ, 'r', encoding='utf-8', newline='') as f:
        fuzz_lines = [line for line in f.read().split('\n') if line != '']
    cpp_records = load_records(CPP_OUT)
    py_records = load_records(EXPECT)

    kinds = {}
    samples = {}
    bad_compact = 0
    bad_pretty = [0] * len(INDENTS)

    for i, line in enumerate(fuzz_lines):
        if i >= len(cpp_records) or i >= len(py_records):
            break
        cpp_row, py_row = cpp_records[i], py_records[i]

        # 紧凑：C++ dump() vs 原始文本
        if cpp_row[0] != line:
            bad_compact += 1
            diffs = []
            walk(json.loads(line), json.loads(cpp_row[0]), '$', diffs)
            for kind, path, x, y in diffs:
                kinds[kind] = kinds.get(kind, 0) + 1
                samples.setdefault(kind, (i, path, x, y))
        # 缩进：C++ dumpIndented(n) vs Python 的 ensure_ascii=False 输出
        for k, indent in enumerate(INDENTS):
            if cpp_row[k + 1] != py_row[k]:
                bad_pretty[k] += 1
                diffs = []
                walk(json.loads(py_row[k]), json.loads(cpp_row[k + 1]), '$', diffs)
                for kind, path, x, y in diffs:
                    kinds[kind] = kinds.get(kind, 0) + 1
                    samples.setdefault(kind, (i, path, x, y))

    total = len(fuzz_lines)
    print('语料 %d 条' % total)
    print('紧凑形式不一致：%d 条' % bad_compact)
    for k, indent in enumerate(INDENTS):
        print('缩进 %d 不一致：%d 条' % (indent, bad_pretty[k]))
    print('-' * 70)
    if not kinds:
        print('没有语义差异。')
        return 0
    for kind, count in sorted(kinds.items(), key=lambda kv: -kv[1]):
        i, path, x, y = samples[kind]
        print('%-8s 共 %d 处；样例 #%d %s：Python=%r  C++=%r'
              % (kind, count, i, path, x, y))
    return 0


if __name__ == '__main__':
    sys.exit(main())
