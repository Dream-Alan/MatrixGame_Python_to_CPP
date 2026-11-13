# -*- coding: utf-8 -*-
"""用真 Python 的 json 模块生成对照文件，再与 C++ 的输出逐字节比较。

用法（工作目录 = 仓库根）：
    python cpp/tests/compare_json.py

脚本做三件事：
1. 用 json.dumps(obj) 和 json.dumps(obj, ensure_ascii=False, indent=n) 生成
   cpp/build/out/py_dump.txt（分节格式与 C++ 的 cpp_dump.txt 完全一致）；
2. 逐字节比较两个文件，报告第一处差异的字节偏移与所在行；
3. 顺便做一次「Python 自己解析 C++ 的输出」检查，确认 C++ 写出来的是
   合法 JSON —— 这一条保证 C++ 版写出的存档 Python 版能读。

**关键点**：这里的数据必须与 cpp/tests/test_json.cpp 里的 buildCases()
一个字段一个字段地对应，改了一边就要改另一边。
"""

import json
import os
import sys

ROOT = os.getcwd()
OUT_DIR = os.path.join(ROOT, 'cpp', 'build', 'out')
CPP_FILE = os.path.join(OUT_DIR, 'cpp_dump.txt')
PY_FILE = os.path.join(OUT_DIR, 'py_dump.txt')


def matrix(rows):
    return [[cell for cell in row] for row in rows]


def build_cases():
    """返回 [(标签, 缩进宽度, 数据), ...]，顺序必须与 C++ 侧一致。"""
    cases = []

    # 1) 关卡进度：紧凑模式
    cases.append(('progress_small', 2, {'mode1': 3, 'mode2': 40}))

    # 2) 带 settings 的进度
    cases.append((
        'progress_settings',
        2,
        {'mode1': 1, 'mode2': 1,
         'settings': {'fullscreen': False, 'show_border': True}},
    ))

    # 3) saved_matrices.json 形状：两条记录、中文名、嵌套字符串矩阵、缩进 2
    cases.append((
        'saved_matrices_2',
        2,
        [
            {'name': '测试矩阵', 'rows': 2, 'cols': 2,
             'created': '2024-01-01 12:00:00',
             'matrix': matrix([['1', '2'], ['3', '4']])},
            {'name': '3×3 单位阵', 'rows': 3, 'cols': 3,
             'created': '2024-02-29 23:59:59',
             'matrix': matrix([['1', '0', '0'], ['0', '1', '0'], ['0', '0', '1']])},
        ],
    ))

    # 4) 空数组 / 空对象 / 嵌套空容器
    cases.append(('empty_array', 2, []))
    cases.append(('empty_object', 2, {}))
    cases.append(('nested_empty', 2, {'list': [], 'dict': {}, 'after': 1}))

    # 5) 需要转义的字符串
    #    紧凑模式 ensure_ascii=True -> 中文变 \uXXXX；
    #    缩进模式 ensure_ascii=False -> 中文原样 UTF-8。两种模式都要对照。
    cases.append((
        'escapes',
        2,
        ['quote:" backslash:\\ tab:\t newline:\n end',
         '中文与 ASCII 混排',
         '',
         'a\r\nb',
         'ctrl:\x01\x1f\b\f',
         'leading/trailing  spaces ',
         '🌰 emoji 走代理对'],
    ))
    cases.append((
        'weird_keys',
        2,
        {'带"引号"的键': 1, 'tab\tkey': '值', '': 0},
    ))

    # 补充：任务书里逐字给出的那个例子
    cases.append((
        'spec_example',
        2,
        [{'name': '测试', 'rows': 1, 'cols': 2, 'matrix': [['1', '2']]}],
    ))

    # 补充：数值边界
    # 说明：as_double_3 / as_double_0 在 Python 里是 float（会写成 3.0、0.0），
    # 而 C++ 按任务约定把「整数值」写成 3、0。这一处刻意不追求逐字节相同，
    # 因为本项目的数值全部来自 int（见 test_json.cpp 里的说明）。
    cases.append((
        'numbers_edge',
        2,
        {'zero': 0, 'neg_one': -1, 'neg_big': -2147483648, 'int_max': 2147483647,
         'long_max': 9223372036854775807, 'long_min': -9223372036854775808,
         'as_double_3': 3, 'as_double_0': 0,
         'as_double_frac': 2.5},
    ))

    # 补充：深层嵌套 + 标量根
    cases.append(('deep_nest', 2, [[1, 2], [], '尾巴']))

    # 补充：不同缩进宽度（含 indent=0 这个 CPython 的特殊行为）
    indent_sample = {'items': [1, {'k': '中'}]}
    cases.append(('indent_0', 0, indent_sample))
    cases.append(('indent_1', 1, indent_sample))
    cases.append(('indent_4', 4, indent_sample))
    cases.append(('indent_8', 8, indent_sample))

    return cases


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    cases = build_cases()

    # ---- 生成 Python 对照文件 ------------------------------------------------
    # 用 newline='' 打开，避免 Windows 把 '\n' 翻译成 '\r\n'：
    # 原程序用的是 open(path, 'w', encoding='utf-8')，在 Windows 上文本模式
    # 确实会写出 CRLF，但那是「文件写入」的换行翻译，与 json 模块本身无关。
    # 这里比较的是 json 的字节输出，所以关掉翻译，只比 json 内容。
    with open(PY_FILE, 'w', encoding='utf-8', newline='') as f:
        for label, indent, data in cases:
            f.write('### ' + label + '\n')
            f.write(json.dumps(data))
            f.write('\n')
            pretty_label = '%s:%d' % (label, indent)
            f.write('### ' + pretty_label + '\n')
            f.write(json.dumps(data, ensure_ascii=False, indent=indent))
            f.write('\n')

    print('Python 输出已写入 %s' % PY_FILE)

    # ---- 逐字节比较 ----------------------------------------------------------
    with open(CPP_FILE, 'rb') as f:
        cpp = f.read()
    with open(PY_FILE, 'rb') as f:
        py = f.read()

    print('=' * 78)
    if cpp == py:
        print('结果：完全一致（C++ %d 字节，Python %d 字节）' % (len(cpp), len(py)))
    else:
        print('结果：不一致（C++ %d 字节，Python %d 字节）' % (len(cpp), len(py)))
        limit = min(len(cpp), len(py))
        diff = next((i for i in range(limit) if cpp[i] != py[i]), limit)
        line_no = cpp[:diff].count(b'\n') + 1
        print('第一处差异：字节偏移 %d（第 %d 行）' % (diff, line_no))
        print('  C++   : %r' % cpp[max(0, diff - 40):diff + 40])
        print('  Python: %r' % py[max(0, diff - 40):diff + 40])

    # ---- 分节报告，定位到具体用例 -------------------------------------------
    print('=' * 78)
    cpp_sections = split_sections(cpp)
    py_sections = split_sections(py)
    ok = 0
    bad = []
    if list(cpp_sections.keys()) != list(py_sections.keys()):
        bad.append('<分节标签或顺序不同>')
    for label in py_sections:
        if cpp_sections.get(label) == py_sections[label]:
            ok += 1
            print('  [ok]   %s' % label)
        else:
            bad.append(label)
            print('  [FAIL] %s' % label)
            print('         Python: %r' % py_sections[label])
            print('         C++   : %r' % cpp_sections.get(label))
    print('=' * 78)
    print('分节比较：%d 节一致，%d 节不一致' % (ok, len(bad)))

    # ---- 反向检查：Python 能不能读懂 C++ 写出来的东西 ------------------------
    print('=' * 78)
    parse_fail = []
    for label, body in cpp_sections.items():
        try:
            json.loads(body.decode('utf-8'))
        except Exception as exc:                       # noqa: BLE001
            parse_fail.append('%s: %s' % (label, exc))
    if parse_fail:
        print('Python 解析 C++ 输出失败：')
        for item in parse_fail:
            print('  ' + item)
    else:
        print('Python 成功解析了 C++ 输出的全部 %d 节 JSON。' % len(cpp_sections))

    if cpp == py and not bad and not parse_fail:
        print('\n全部通过：C++ 与 Python 的输出逐字节一致。')
        return 0
    print('\n存在差异，需要修。')
    return 1


def split_sections(blob):
    """把 "### 标签\\n内容\\n" 的分节文件拆成 {标签: 内容字节}，保持顺序。"""
    sections = {}
    for chunk in blob.split(b'### '):
        if not chunk:
            continue
        newline = chunk.find(b'\n')
        if newline < 0:
            continue
        label = chunk[:newline].decode('utf-8')
        body = chunk[newline + 1:]
        if body.endswith(b'\n'):
            body = body[:-1]
        sections[label] = body
    return sections


if __name__ == '__main__':
    sys.exit(main())
