#!/usr/bin/env python3
"""Write the list of XLua 2 functions and their Lua parameters and results, for test_glue_calls.cpp.

Usage: gen_glue_calls.py <Lua header dir> <fake_xplm.cpp> <output .inc>

The Lua headers in deploy/include declare each function that XLua registers, with LuaLS annotations:

    ---@field XPLMGetNavAidInfo fun(inRef: XPLMNavRef): { outType: XPLMNavType, outID: string }

The script reads these annotations and resolves each type to a kind that the test can make or read:
integer, number, string, boolean or handle. A function with a parameter of another kind (a callback, a
struct table, an array, "any" or "userdata") gets a skip reason, and the test does not call it. So does a
function that fake_xplm.cpp defines, because the fake reads the handles that the test makes up, and an
XLua helper (XLua...), because it works on objects of XLua and has its own tests.
"""
import os
import re
import sys

header_dir, fake_path, out_path = sys.argv[1], sys.argv[2], sys.argv[3]

# The XPLM functions that fake_xplm.cpp defines: a line that starts with a type and then the name.
faked = set(re.findall(r'^[A-Za-z][\w\s\*]*?\b(XPLM\w+)\s*\(', open(fake_path, encoding='utf-8').read(), re.M))

aliases, handles, enums, classes = {}, set(), set(), set()
functions = []

for header in sorted(f for f in os.listdir(header_dir) if f.endswith('.lua')):
    for line in open(os.path.join(header_dir, header), encoding='utf-8'):
        line = line.rstrip('\n')
        if m := re.match(r'---@alias\s+(\w+)\s+(.+)$', line):
            aliases[m.group(1)] = m.group(2).strip()
        elif m := re.match(r'---@enum\s+(\w+)', line):
            enums.add(m.group(1))
        elif m := re.match(r'---@class\s+(\w+)\s*:\s*userdata', line):
            handles.add(m.group(1))
        elif m := re.match(r'---@class\s+(\w+)\s*$', line):
            classes.add(m.group(1))
        elif m := re.match(r'---@field\s+(\w+)\s+fun\((.*)$', line):
            # The imgui fields are not XPLM functions.
            if re.match(r'(XPLM|XLua)', m.group(1)):
                functions.append((m.group(1), m.group(2)))
        elif re.match(r'---@field\s', line) and re.search(r'\bfun\s*[(<]', line):
            sys.exit(f'gen_glue_calls.py: cannot read the function line "{line}" in {header}')


def split_top(text, sep=','):
    """Splits text at sep where no (), {} or [] is open."""
    parts, depth, cur = [], 0, ''
    for ch in text:
        if ch in '({[':
            depth += 1
        elif ch in ')}]':
            depth -= 1
        if ch == sep and depth == 0:
            parts.append(cur.strip())
            cur = ''
        else:
            cur += ch
    if cur.strip():
        parts.append(cur.strip())
    return parts


def close_paren(text):
    """The index of the ")" that closes the "(" before text."""
    depth = 1
    for i, ch in enumerate(text):
        if ch == '(':
            depth += 1
        elif ch == ')':
            depth -= 1
            if depth == 0:
                return i
    sys.exit(f'gen_glue_calls.py: no closing parenthesis in "{text}"')


def kind_of(t, seen=()):
    """The kind of a Lua type, or None if the test cannot make or read it."""
    t = t.strip().rstrip('?')
    if t in ('integer', 'number', 'string', 'boolean'):
        return t
    if t in enums:
        return 'integer'
    if t in handles:
        return 'handle'
    if t in aliases and t not in seen:
        return kind_of(aliases[t], seen + (t,))
    return None


def result_kind_of(t):
    """The kind of a result type. A result that the header declares as userdata must be a handle."""
    if t.strip().rstrip('?') == 'userdata':
        return 'handle'
    return kind_of(t)


entries = []
for name, rest in functions:
    end = close_paren(rest)
    params_text, results_text = rest[:end], rest[end + 1:].strip()
    if name.startswith('XLua'):
        skip = 'an XLua helper, not a wrapper of an XPLM function'
    elif name in faked:
        skip = 'fake_xplm.cpp defines it'
    else:
        skip = ''
    params = []
    for p in split_top(params_text):
        pname, _, ptype = p.partition(':')
        # An optional parameter has a "?" after its name. The test gives it a value.
        pname = pname.strip().rstrip('?')
        kind = kind_of(ptype)
        if kind is None:
            skip = skip or f'parameter {pname.strip()} has the type {ptype.strip()}'
        params.append((pname.strip(), kind))

    results = []
    if results_text.startswith(':'):
        for index, r in enumerate(split_top(results_text[1:])):
            if r.startswith('{'):
                for field in split_top(r.strip()[1:-1]):
                    fname, _, ftype = field.partition(':')
                    results.append((index, fname.strip(), result_kind_of(ftype), ftype.strip()))
            else:
                results.append((index, '', result_kind_of(r), r))
    entries.append((name, params, results, skip))

if len(entries) < 250:
    sys.exit(f'gen_glue_calls.py: found only {len(entries)} functions; the header format changed')

lines = ['// Generated by gen_glue_calls.py from the Lua headers. Do not edit.', '']
for name, params, results, skip in entries:
    p = ', '.join(f'{{ "{n}", glue_kind::{k or "none"} }}' for n, k in params)
    r = ', '.join(f'{{ {i}, "{f}", glue_kind::{k or "none"}, "{t}" }}' for i, f, k, t in results)
    lines.append(f'{{ "{name}", {{ {p} }}, {{ {r} }}, "{skip}" }},')

with open(out_path, 'w') as f:
    f.write('\n'.join(lines) + '\n')
