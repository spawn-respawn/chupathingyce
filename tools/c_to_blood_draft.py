#!/usr/bin/env python3
"""Generate a reviewable Blood draft from a C source file.

This is deliberately a drafting aid, not a correctness-preserving transpiler.
It recognizes top-level function definitions, maps scalar C types and the
simplest statements, and leaves explicit TODO markers for pointer operations,
control flow, and declarations it cannot translate safely. Never accept a
generated draft as a completed migration without comparing it with the C.
"""
from __future__ import annotations

import argparse
import re
from dataclasses import dataclass
from pathlib import Path


@dataclass
class CFunction:
    return_type: str
    name: str
    parameters: list[str]
    body: str
    line: int


def _clean_c(text: str) -> str:
    """Replace comments and string/character contents with spaces, preserving newlines."""
    out = list(text)
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        if c == '/' and i + 1 < n and text[i + 1] == '/':
            while i < n and text[i] != '\n':
                out[i] = ' '
                i += 1
        elif c == '/' and i + 1 < n and text[i + 1] == '*':
            out[i] = out[i + 1] = ' '
            i += 2
            while i < n and not (text[i] == '*' and i + 1 < n and text[i + 1] == '/'):
                if text[i] != '\n':
                    out[i] = ' '
                i += 1
            if i < n:
                out[i] = ' '
                if i + 1 < n:
                    out[i + 1] = ' '
                i += 2
        elif c in ('"', "'"):
            quote = c
            out[i] = ' '
            i += 1
            while i < n:
                if text[i] == '\\' and i + 1 < n:
                    out[i] = out[i + 1] = ' '
                    i += 2
                    continue
                ch = text[i]
                if ch != '\n':
                    out[i] = ' '
                i += 1
                if ch == quote:
                    break
        else:
            i += 1
    return ''.join(out)


def _line_at(text: str, offset: int) -> int:
    return text.count('\n', 0, offset) + 1


def _matching(text: str, start: int, opening: str, closing: str) -> int:
    depth = 0
    for i in range(start, len(text)):
        if text[i] == opening:
            depth += 1
        elif text[i] == closing:
            depth -= 1
            if depth == 0:
                return i
    raise ValueError(f'unmatched {opening!r} at {start}')


def _split_parameters(text: str) -> list[str]:
    parts: list[str] = []
    start = 0
    depth = 0
    for i, c in enumerate(text):
        if c in '([':
            depth += 1
        elif c in ')]':
            depth -= 1
        elif c == ',' and depth == 0:
            parts.append(text[start:i].strip())
            start = i + 1
    tail = text[start:].strip()
    if tail:
        parts.append(tail)
    if parts == ['void']:
        return []
    return parts


_FUNC_PREFIX = re.compile(
    r'^(?P<ret>(?:[A-Za-z_]\w*(?:\s|\*)+)+)'
    r'(?P<name>[A-Za-z_]\w*)\s*\((?P<params>[^;{}]*)\)\s*$', re.S)


def extract_functions(source: str) -> list[CFunction]:
    cleaned = _clean_c(source)
    functions: list[CFunction] = []
    # Find every top-level opening brace. Track strings/comments are already clean.
    depth = 0
    segment_start = 0
    i = 0
    while i < len(cleaned):
        c = cleaned[i]
        if c == '{':
            if depth == 0:
                prefix = cleaned[segment_start:i].strip()
                # Drop preprocessor lines and leading attributes from the prefix.
                lines = [line for line in prefix.splitlines()
                         if not line.lstrip().startswith('#')]
                prefix = '\n'.join(lines).strip()
                match = _FUNC_PREFIX.match(prefix)
                close = _matching(cleaned, i, '{', '}')
                body_start, body_end = i + 1, close
                if match and '=' not in prefix and not re.search(r'\b(?:struct|union|enum)\b\s*$', prefix):
                    ret = ' '.join(match.group('ret').split())
                    name = match.group('name')
                    if name not in ('if', 'for', 'while', 'switch'):
                        functions.append(CFunction(
                            return_type=ret, name=name,
                            parameters=_split_parameters(match.group('params')),
                            body=source[body_start:body_end],
                            line=_line_at(cleaned, segment_start + len(cleaned[segment_start:i]) - len(prefix)),
                        ))
                i = close + 1
                segment_start = i
                continue
            depth += 1
        elif c == '}':
            if depth > 0:
                depth -= 1
            else:
                segment_start = i + 1
        elif c == ';' and depth == 0:
            segment_start = i + 1
        i += 1
    return functions


_SCALAR_TYPES = {
    'void': '()',
    'bool': 'bool',
    'boolean': 'bool',
    'char': 'i8',
    'signed char': 'i8',
    'unsigned char': 'u8',
    'byte': 'u8',
    'uint8_t': 'u8',
    'int8_t': 'i8',
    'short': 'i16',
    'unsigned short': 'u16',
    'word': 'u16',
    'uint16_t': 'u16',
    'int16_t': 'i16',
    'int': 'i32',
    'signed int': 'i32',
    'unsigned int': 'u32',
    'unsigned': 'u32',
    'int32_t': 'i32',
    'uint32_t': 'u32',
    'int64_t': 'i64',
    'uint64_t': 'u64',
    'long': 'i64',
    'unsigned long': 'u64',
    'long long': 'i64',
    'unsigned long long': 'u64',
    'float': 'f32',
    'real': 'f32',
    'double': 'f64',
    'size_t': 'u64',
    'uintptr_t': 'u64',
}


def blood_type(c_type: str) -> tuple[str, bool]:
    """Return (Blood type, needs review)."""
    value = ' '.join(c_type.replace('\n', ' ').split())
    while value.startswith('const '):
        value = value[6:].strip()
    # Qualifiers before the type and after a pointer are not semantic in Blood.
    value = re.sub(r'\b(static|volatile|register|extern)\b', '', value).strip()
    pointer = '*' in value
    if pointer:
        base = value.replace('*', '').replace('const', '').strip()
        # Keep a readable aliases hint; callers are expected to choose slices,
        # handles, or explicit address types during review.
        return f'u64 /* TODO {base} pointer */', True
    if value in _SCALAR_TYPES:
        return _SCALAR_TYPES[value], False
    if value.startswith(('struct ', 'union ', 'enum ')):
        return 'u64 /* TODO ' + value + ' value */', True
    # typedef names are common in Halo. Emit a placeholder rather than pretend.
    if not re.fullmatch(r'[A-Za-z_]\w*', value):
        return 'u64 /* TODO type: ' + value + ' */', True
    return f'u64 /* TODO {value} */', True


def blood_parameters(parameters: list[str]) -> tuple[list[str], bool]:
    result: list[str] = []
    review = False
    for parameter in parameters:
        value = ' '.join(parameter.replace('\n', ' ').split())
        # Function pointer parameters are not mechanically translatable.
        if '(*' in value:
            result.append('/* TODO function pointer parameter: ' + value.replace('*/', '* /') + ' */ callback: u64')
            review = True
            continue
        match = re.match(r'^(.*?)([A-Za-z_]\w*)(?:\s*\[[^\]]*\])?$', value)
        if not match:
            result.append('/* TODO parameter: ' + value.replace('*/', '* /') + ' */ arg: u64')
            review = True
            continue
        c_type, name = match.group(1).strip(), match.group(2)
        arrays = bool(re.search(r'\[\s*[^\]]*\]\s*$', value))
        if arrays and '*' not in c_type:
            c_type += '*'
        btype, need = blood_type(c_type)
        result.append(f'{name}: {btype}')
        review = review or need
    return result, review


def _strip_semicolon(line: str) -> str:
    value = line.rstrip()
    return value[:-1].rstrip() if value.endswith(';') else value


def _expr(expr: str) -> tuple[str, bool]:
    """Translate simple C expressions. Return (text, needs_review)."""
    original = expr.strip()
    value = original
    todo = False
    # Remove common address/dereference tokens but mark them.
    if re.search(r'->', value):
        value = value.replace('->', '.')
    if re.search(r'(?<![=!<>])\bNULL\b', value):
        value = re.sub(r'\bNULL\b', '0', value)
    if re.search(r'\bTRUE\b', value):
        value = re.sub(r'\bTRUE\b', 'true', value)
    if re.search(r'\bFALSE\b', value):
        value = re.sub(r'\bFALSE\b', 'false', value)
    if re.search(r'(?<![.A-Za-z0-9_])([A-Za-z_]\w*)\s*\+\+|([A-Za-z_]\w*)\s*--', value):
        todo = True
    if (re.search(r'(?<![.A-Za-z0-9_])[&*]\s*[A-Za-z_(]', value) and
            re.search(r'(?<![0-9A-Za-z_)])\*\s*[A-Za-z_(]|\bsizeof\b|\bcsmem|csmemset|csstr|GetLastError', value)):
        todo = True
    if re.search(r'\(\s*(?:const\s+)?(?:unsigned\s+)?(?:char|short|int|long|word|byte|boolean|real|u?int\d+_t|struct\s+\w+|void)\s*\**\s*\)', value):
        todo = True
    # Ternary is not a safe mechanical rewrite.
    if '?' in value:
        todo = True
    return value, todo


_SCALAR_PATTERN = (
    r'(?:static\s+|const\s+|volatile\s+|register\s+)*'
    r'(?:unsigned\s+)?(?:signed\s+)?'
    r'(?:long\s+long|unsigned\s+long|long|short|char|int|[us]?int(?:8|16|32|64)_t|'
    r'boolean|bool|word|byte|real|float|double|size_t|uintptr_t|'
    r'struct\s+\w+|union\s+\w+|enum\s+\w+)'
)
_DECL = re.compile(
    r'^(?P<type>' + _SCALAR_PATTERN + r')(?P<ptr>(?:\s*\*+)?)\s+'
    r'(?P<name>[A-Za-z_]\w*)\s*(?:=\s*(?P<init>.+))?$', re.S)


def translate_body(body: str, indent: int = 1) -> tuple[list[str], bool]:
    """Translate a few simple statements. Unsupported lines remain TODO comments."""
    lines: list[str] = []
    review = False
    pad = '    ' * indent

    def add(raw: str, *, unknown: bool = False) -> None:
        nonlocal review
        text = raw.strip()
        if not text:
            return
        if unknown:
            review = True
            lines.append(f'{pad}// TODO translate C: {text}')
            return
        lines.append(f'{pad}{text}')

    for source_line in body.splitlines():
        line = source_line.strip()
        if not line:
            continue
        if line in ('{', '}'):
            continue
        if line.startswith('//'):
            continue
        if line.startswith('#'):
            add(line, unknown=True)
            continue
        # Collapse a simple one-line block? Keep line-by-line so unsupported
        # multi-line constructs remain visibly marked instead of misconverted.
        if line.startswith(('switch ', 'goto ', 'do ', 'do{', 'sizeof(', 'typedef ', 'union ', 'struct ')):
            add(line, unknown=True)
            continue
        if line.startswith('for '):
            add(line, unknown=True)
            continue
        if line.startswith('else if'):
            match = re.match(r'^else\s+if\s*\((?P<cond>.*)\)\s*\{?$', line)
            if match:
                value, todo = _expr(match.group('cond'))
                if todo:
                    add(line, unknown=True)
                else:
                    add(f'else if {value} {{')
            else:
                add(line, unknown=True)
            continue
        if line.startswith('else'):
            add('else {' if line.endswith('{') or line == 'else' else 'else {')
            if not line.endswith('{'):
                add(line + ' // TODO', unknown=True)
            continue
        if line.startswith('if '):
            match = re.match(r'^if\s*\((?P<cond>.*)\)\s*\{?$', line)
            if match:
                value, todo = _expr(match.group('cond'))
                if todo:
                    add(line, unknown=True)
                else:
                    add(f'if {value} {{')
            else:
                add(line, unknown=True)
            continue
        if line.startswith('while '):
            match = re.match(r'^while\s*\((?P<cond>.*)\)\s*\{?$', line)
            if match:
                value, todo = _expr(match.group('cond'))
                if todo:
                    add(line, unknown=True)
                else:
                    add(f'while {value} {{')
            else:
                add(line, unknown=True)
            continue
        if line.startswith('return'):
            expr = line[6:].strip()
            if expr.endswith(';'):
                expr = expr[:-1]
            value, todo = _expr(expr) if expr else ('', False)
            if todo:
                add(line, unknown=True)
            else:
                add('return' + (f' {value}' if value else ''))
            continue
        if line.startswith(('++', '--')):
            add(line, unknown=True)
            continue
        # Assignment/declaration/statement.
        if line.endswith(';'):
            line = line[:-1].strip()
        if line.startswith('*'):
            # A leading star is a C pointer declaration or a dereference;
            # neither maps mechanically.
            add(line + ';', unknown=True)
            continue
        declaration = _DECL.match(line)
        if declaration:
            c_type = declaration.group('type') + (declaration.group('ptr') or '')
            name = declaration.group('name')
            init = declaration.group('init') or ''
            btype, need = blood_type(c_type)
            value, todo = _expr(init) if init else ('', False)
            if need or todo:
                add(source_line, unknown=True)
            else:
                suffix = f' = {value}' if value else ''
                # Type annotation helps the reviewer retain the C width.
                add(f'let {name}: {btype}{suffix}')
            continue
        if re.match(r'^[A-Za-z_]\w*(?:\s*\[[^\]]*\])?(?:\.[A-Za-z_]\w*)*\s*(?:[+\-*/%|&^<>]?=|\+\+|--)\s*', line):
            if '++' in line or '--' in line:
                add(line + ';', unknown=True)
            else:
                lhs, rhs = line.split('=', 1)
                value, todo = _expr(rhs)
                if todo:
                    add(line + ';', unknown=True)
                else:
                    add(f'{lhs.strip()} = {value}')
            continue
        if re.match(r'^[A-Za-z_]\w*(?:\.[A-Za-z_]\w*|\->[A-Za-z_]\w*)*\s*\(', line):
            value, todo = _expr(line)
            if todo:
                add(line + ';', unknown=True)
            else:
                add(value)
            continue
        add(line + (';' if not line.endswith(';') else ''), unknown=True)

    return lines, review


def translate_function(function: CFunction) -> tuple[list[str], bool]:
    result_type, result_review = blood_type(function.return_type)
    params, params_review = blood_parameters(function.parameters)
    body_lines, body_review = translate_body(function.body)
    signature = f'pub fn {function.name}({", ".join(params)}) -> {result_type} {{'
    if result_review or params_review:
        signature = f'// TODO review signature for {function.name} (C line {function.line})\n' + signature
    return [signature, *body_lines, '}'], result_review or params_review or body_review


def draft_module(source: str, namespace: str = 'chupa.halo') -> tuple[str, int, int]:
    functions = extract_functions(source)
    out = [
        f'namespace {namespace}',
        '',
        '// DRAFT generated by tools/c_to_blood_draft.py. This is not a completed',
        '// migration: TODO entries need manual translation and C parity tests.',
        '',
    ]
    review_count = 0
    for function in functions:
        lines, review = translate_function(function)
        if review:
            review_count += 1
        out.extend(lines)
        out.append('')
    return '\n'.join(out).rstrip() + '\n', len(functions), review_count


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('-o', '--output', type=Path,
                        help='draft path; defaults to build/<stem>.draft.blood')
    parser.add_argument('--namespace', default='chupa.halo')
    args = parser.parse_args()
    source_path: Path = args.source
    output = args.output or Path('build') / (source_path.stem + '.draft.blood')
    text, functions, review = draft_module(source_path.read_text(encoding='utf-8', errors='replace'),
                                           args.namespace)
    # Do not overwrite an existing draft without an explicit output path.
    if output.exists() and args.output is None and output.read_text(encoding='utf-8') != text:
        raise SystemExit(f'not overwriting existing draft {output}; pass -o PATH')
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(text, encoding='utf-8')
    print(f'{functions} functions, {review} need review -> {output}')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
