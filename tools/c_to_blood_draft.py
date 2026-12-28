#!/usr/bin/env python3
"""Generate a reviewable Blood draft from a C source file.

This is a conservative drafting aid, not a correctness-preserving transpiler.
A small C lexer removes comments/preprocessor text and tokenizes numeric
literals, function signatures and statements. Supported scalar code is
translated mechanically; anything involving pointers, control flow we cannot
represent safely, or unknown C syntax stays in a single-line ``// TODO``
comment so the draft remains syntactically valid Blood for typecheck review.
"""
from __future__ import annotations

import argparse
import re
from dataclasses import dataclass
from pathlib import Path


@dataclass
class Token:
    text: str
    kind: str
    line: int


@dataclass
class CFunction:
    return_type: str
    name: str
    parameters: list[str]
    body: str
    line: int


_TOKEN_RE = re.compile(
    r'(?P<ident>[A-Za-z_$]\w*)'
    r'|(?P<number>(?:0[xX][0-9A-Fa-f]+|0[bB][01]+|(?:\d+\.\d*|\.\d+|\d+)(?:[eE][+-]?\d+)?)[uUlLfF]*)'
    r'|(?P<string>"(?:\\.|[^"\\])*")'
    r"|(?P<char>'(?:\\.|[^'\\])*')"
    r'|(?P<punct>>>=|<<=|\.\.\.|->|\+\+|--|\+=|-=|\*=|/=|%=|&=|\|=|\^=|==|!=|<=|>=|&&|\|\||<<|>>|##)'
    r'|(?P<other>.)',
    re.S,
)
_PUNCT_CHARS = set('{}()[];,.:?+-*/%&|^~!=<>"')


def _preprocessor_directive(line: str) -> tuple[str, str]:
    body = line.lstrip()[1:].strip()
    parts = body.split(None, 1)
    if not parts:
        return '', ''
    return parts[0], (parts[1].strip() if len(parts) > 1 else '')


def _tokenize(source: str) -> list[Token]:
    """Tokenize C, dropping comments and preprocessor text.

    Preprocessor directives are consumed line by line. Conditional branches
    keep the first active branch (``#ifdef X ... #else ... #endif``): the
    selected body is enough for a reviewable draft and avoids duplicate
    definitions from both arms of the same C file.
    """
    tokens: list[Token] = []
    i = 0
    n = len(source)
    line = 1
    at_line_start = True  # only whitespace seen on this line
    active = True
    # entries are (parent_active, branch_already_taken)
    condition_stack: list[tuple[bool, bool]] = []
    while i < n:
        c = source[i]
        if c == '\n':
            line += 1
            i += 1
            at_line_start = True
            continue
        if c in ' \t\r\f\v':
            i += 1
            continue
        if c == '/' and i + 1 < n and source[i + 1] == '/':
            i += 2
            while i < n and source[i] != '\n':
                i += 1
            continue
        if c == '/' and i + 1 < n and source[i + 1] == '*':
            i += 2
            while i < n and not (source[i] == '*' and i + 1 < n and source[i + 1] == '/'):
                if source[i] == '\n':
                    line += 1
                i += 1
            i = min(n, i + 2)
            continue
        if c == '#' and at_line_start:
            start = i
            # Consume the logical directive line, including backslash continuations.
            while i < n:
                if source[i] == '\n' and (i == 0 or source[i - 1] != '\\'):
                    break
                if source[i] == '\n':
                    line += 1
                i += 1
            directive_text = source[start:i].replace('\\\n', ' ').replace('\\\r\n', ' ')
            word, rest = _preprocessor_directive(directive_text)
            if word in ('if', 'ifdef', 'ifndef'):
                condition = not (word == 'if' and rest.strip() == '0')
                new_active = active and condition
                condition_stack.append((active, new_active))
                active = new_active
            elif word in ('elif', 'else'):
                if condition_stack:
                    parent, taken = condition_stack[-1]
                    if word == 'elif':
                        condition = rest.strip() != '0'
                        active = parent and not taken and condition
                    else:
                        active = parent and not taken
                    if active:
                        condition_stack[-1] = (parent, True)
            elif word == 'endif':
                if condition_stack:
                    parent, _taken = condition_stack.pop()
                    active = parent
            at_line_start = True
            continue
        at_line_start = False
        if not active:
            i += 1
            continue
        match = _TOKEN_RE.match(source, i)
        assert match is not None
        kind = match.lastgroup or 'other'
        text = match.group(0)
        if kind == 'other' and text in _PUNCT_CHARS:
            kind = 'punct'
        tokens.append(Token(text, kind, line))
        line += text.count('\n')
        i = match.end()
    return tokens

def _tokens_text(tokens: list[Token]) -> str:
    """Render tokens as a compact single-line C snippet for TODO comments."""
    text = ' '.join(t.text for t in tokens)
    text = text.replace('\r', ' ').replace('\n', ' ')
    return ' '.join(text.split())


_BLOOD_KEYWORDS = {
    'as', 'break', 'catch', 'const', 'continue', 'defer', 'else', 'enum',
    'err', 'errdefer', 'export', 'extern', 'fail', 'fails', 'false', 'fn',
    'for', 'from', 'if', 'impl', 'import', 'in', 'is', 'let', 'linear',
    'loop', 'match', 'move', 'mut', 'namespace', 'needs', 'none', 'not',
    'null', 'ok', 'provide', 'pub', 'region', 'repr', 'return', 'self',
    'Self', 'some', 'static', 'struct', 'test', 'trait', 'true', 'try',
    'type', 'use', 'where', 'while', 'with',
}


def _ident(name: str) -> str:
    return f'r#{name}' if name in _BLOOD_KEYWORDS else name


def _matching(tokens: list[Token], start: int, opening: str, closing: str) -> int:
    depth = 0
    for i in range(start, len(tokens)):
        if tokens[i].text == opening:
            depth += 1
        elif tokens[i].text == closing:
            depth -= 1
            if depth == 0:
                return i
    return len(tokens) - 1


def _split_top(tokens: list[Token], separator: str) -> list[list[Token]]:
    parts: list[list[Token]] = []
    start = 0
    depth = 0
    for i, token in enumerate(tokens):
        if token.text in '([{':
            depth += 1
        elif token.text in ')]}':
            depth = max(0, depth - 1)
        elif token.text == separator and depth == 0:
            parts.append(tokens[start:i])
            start = i + 1
    parts.append(tokens[start:])
    return parts


def _function_header(tokens: list[Token]) -> tuple[list[Token], str, list[Token]] | None:
    """Return (return type, name, parameter tokens) for a function header."""
    if not tokens or any(token.text == '=' for token in tokens):
        return None
    if tokens[0].text in ('typedef', 'enum', 'struct', 'union'):
        # A struct/enum/union body has no function parameter list before '{'.
        if not any(token.text == '(' for token in tokens):
            return None
    parens: list[tuple[int, int]] = []
    i = 0
    while i < len(tokens):
        if tokens[i].text == '(':
            close = _matching(tokens, i, '(', ')')
            parens.append((i, close))
            i = close + 1
            continue
        if tokens[i].text in ('[', '{', '}'):
            return None
        i += 1
    if not parens:
        return None
    open_i, close_i = parens[0]
    if open_i == 0:
        return None
    name_token = tokens[open_i - 1]
    if name_token.kind != 'ident' or name_token.text in ('if', 'for', 'while', 'switch', 'sizeof'):
        return None
    # Trailing tokens after the parameter list may be attributes only.
    trailing = tokens[close_i + 1:]
    if trailing and not all(t.kind in ('ident', 'punct') for t in trailing):
        return None
    return tokens[:open_i - 1], name_token.text, tokens[open_i + 1:close_i]


def _tokenize_function_body(tokens: list[Token]) -> str:
    # Re-serialize body tokens so translate_body can work from source-like text
    # without C comments blocking translation. Line boundaries are retained.
    if not tokens:
        return ''
    lines: list[str] = []
    current: list[str] = []
    last_line = tokens[0].line
    for token in tokens:
        if token.line != last_line and current:
            lines.append(' '.join(current))
            current = []
            last_line = token.line
        current.append(token.text)
        last_line = token.line
    if current:
        lines.append(' '.join(current))
    return '\n'.join(lines)


def extract_functions(source: str) -> list[CFunction]:
    tokens = _tokenize(source)
    functions: list[CFunction] = []
    segment_start = 0
    i = 0
    while i < len(tokens):
        token = tokens[i]
        if token.text == '{':
            close = _matching(tokens, i, '{', '}')
            header = _function_header(tokens[segment_start:i])
            if header is not None:
                return_type_tokens, name, parameter_tokens = header
                params = _split_top(parameter_tokens, ',')
                # Keep every parameter as its source-like text for blood_parameters.
                param_texts = [_tokens_text(p) for p in params if p]
                if not param_texts and _tokens_text(parameter_tokens).strip() == 'void':
                    param_texts = []
                body_tokens = tokens[i + 1:close]
                if not any(existing.name == name for existing in functions):
                    functions.append(CFunction(
                        return_type=_tokens_text(return_type_tokens),
                        name=name,
                        parameters=param_texts,
                        body=_tokenize_function_body(body_tokens),
                        line=return_type_tokens[0].line if return_type_tokens else token.line,
                    ))
            i = close + 1
            segment_start = i
            continue
        if token.text == ';':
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


def blood_type(c_type: str) -> tuple[str, bool, str]:
    """Return (Blood type, needs review, note)."""
    value = ' '.join(c_type.replace('\n', ' ').split())
    while value.startswith('const '):
        value = value[6:].strip()
    value = re.sub(r'\b(static|volatile|register|extern)\b', '', value).strip()
    pointer = '*' in value
    if pointer:
        base = value.replace('*', '').replace('const', '').strip()
        return 'u64', True, f'{base} pointer'
    if value in _SCALAR_TYPES:
        return _SCALAR_TYPES[value], False, ''
    if value.startswith(('struct ', 'union ', 'enum ')):
        return 'u64', True, f'{value} value'
    if not re.fullmatch(r'[A-Za-z_]\w*', value):
        return 'u64', True, f'type: {value}'
    return 'u64', True, value


def _parse_param(parameter: str) -> tuple[str, str, bool, str]:
    """Return (Blood name, Blood type, review, note)."""
    value = ' '.join(parameter.replace('\n', ' ').split())
    if not value or value == 'void':
        return '', '', False, ''
    if '(*' in value or '(*' in value.replace(' ', ''):
        return 'callback', 'u64', True, 'function pointer parameter'
    clean = re.sub(r'\[[^\]]*\]', ' *', value)
    tokens = re.findall(r'[A-Za-z_]\w*|\*+', clean)
    if not tokens:
        return 'arg', 'u64', True, f'parameter: {value}'
    name = None
    if len(tokens) >= 2 and tokens[-1].isidentifier():
        # Handle "unsigned int" / "struct foo *" with no explicit name.
        if tokens[-1] not in _SCALAR_TYPES and tokens[-1] not in ('struct', 'union', 'enum'):
            name = tokens[-1]
            type_tokens = tokens[:-1]
        else:
            type_tokens = tokens
    else:
        type_tokens = tokens
    if name is None:
        name = 'arg0'
    c_type = ' '.join(type_tokens)
    btype, review, note = blood_type(c_type)
    return _ident(name), btype, review, note


def blood_parameters(parameters: list[str]) -> tuple[list[str], bool, list[str]]:
    result: list[str] = []
    notes: list[str] = []
    review = False
    used: dict[str, int] = {}
    for index, parameter in enumerate(parameters):
        name, btype, need, note = _parse_param(parameter)
        if name.startswith('arg') and name[3:].isdigit():
            name = f'arg{index}'
        if not name:
            continue
        if name in used:
            used[name] += 1
            name = f'{name}_{used[name]}'
        else:
            used[name] = 1
        result.append(f'{name}: {btype}')
        if note:
            notes.append(note)
        review = review or need
    return result, review, notes


def _blood_int_suffix(suffix: str) -> str:
    if not suffix:
        return ''
    lower = suffix.lower()
    unsigned = 'u' in lower
    longs = lower.count('l')
    if longs:
        return 'u64' if unsigned else 'i64'
    if unsigned:
        return 'u32'
    return ''


def _number(text: str) -> str:
    """Convert a C numeric literal suffix to a Blood suffix."""
    if text[:2].lower() in ('0x', '0b'):
        match = re.fullmatch(r'(0[xX][0-9A-Fa-f]+|0[bB][01]+)([uUlL]*)', text)
        if not match:
            return text
        digits, suffix = match.groups()
        return digits + _blood_int_suffix(suffix)
    match = re.fullmatch(r'(\d+)([uUlL]*)', text)
    if match and '.' not in text and 'e' not in text.lower():
        digits, suffix = match.groups()
        return digits + _blood_int_suffix(suffix)
    is_float = any(ch in text for ch in '.eE')
    if is_float:
        suffix = ''
        if text.endswith(('f', 'F')):
            text, suffix = text[:-1], 'f32'
        elif text.endswith(('l', 'L')):
            text, suffix = text[:-1], 'f64'
        if text.startswith('.'):
            text = '0' + text
        if text.endswith('.'):
            text = text + '0'
        exp = re.search(r'[eE][+-]?\d+$', text)
        if exp:
            mantissa = text[:exp.start()]
            if '.' not in mantissa:
                mantissa += '.0'
            text = mantissa + exp.group(0).lower()
        return text + suffix
    return text


def _decode_c_char(text: str) -> bytes | None:
    """Decode a simple C character literal body to bytes."""
    inner = text[1:-1]
    out = bytearray()
    i = 0
    escapes = {'n': 10, 'r': 13, 't': 9, '0': 0, '\\': 92, "'": 39, '"': 34,
               'a': 7, 'b': 8, 'f': 12, 'v': 11, '?': 63}
    while i < len(inner):
        ch = inner[i]
        if ch != '\\':
            code = ord(ch)
            if code > 127:
                return None
            out.append(code)
            i += 1
            continue
        i += 1
        if i >= len(inner):
            return None
        esc = inner[i]
        i += 1
        if esc in escapes:
            out.append(escapes[esc])
        elif esc == 'x':
            digits = ''
            while i < len(inner) and inner[i] in '0123456789abcdefABCDEF':
                digits += inner[i]
                i += 1
            if not digits:
                return None
            value = int(digits, 16)
            if value > 255:
                return None
            out.append(value)
        elif esc in '01234567':
            digits = esc
            while i < len(inner) and len(digits) < 3 and inner[i] in '01234567':
                digits += inner[i]
                i += 1
            out.append(int(digits, 8) & 0xFF)
        else:
            return None
    return bytes(out)


def _char_literal(text: str) -> tuple[str, bool]:
    decoded = _decode_c_char(text)
    if decoded is None or len(decoded) == 0:
        return text, True
    if len(decoded) == 1:
        return text, False
    # C multi-character constants (FourCC tags such as 'head') are packed
    # big-endian into an integer by the original Halo compiler.
    value = int.from_bytes(decoded, 'big')
    return f'0x{value:X}u32', False


def _string_literal(text: str) -> tuple[str, bool]:
    # Blood only accepts ASCII strings and hex escapes <= 0x7f.
    for match in re.finditer(r'\\x([0-9A-Fa-f]+)', text):
        if int(match.group(1), 16) > 0x7F:
            return text, True
    if '\\u' in text or '\\U' in text:
        return text, True
    return text, False


_BINARY_OPS = {
    '=', '+=', '-=', '*=', '/=', '%=', '&=', '|=', '^=', '<<=', '>>=',
    '+', '-', '*', '/', '%', '<', '>', '<=', '>=', '==', '!=',
    '&&', '||', '&', '|', '^', '<<', '>>',
}
_UNARY_EXPR_START = {'(', '[', ',', '=', '+=', '-=', '*=', '/=', '%=', '&=', '|=', '^=',
                     '<<=', '>>=', '?', ':', 'return', '&&', '||', '==', '!=', '<', '>',
                     '<=', '>=', '+', '-', '*', '/', '%', '&', '|', '^', '<<', '>>'}


_C_TYPE_WORDS = set(_SCALAR_TYPES) | {
    'struct', 'union', 'enum', 'const', 'volatile', 'unsigned', 'signed',
    'long', 'short', 'int', 'char', 'float', 'double', 'void', 'static',
    'extern', 'register', 'typedef',
}


def _is_type_like(tokens: list[Token]) -> bool:
    if not tokens:
        return False
    return all(token.text == '*' or token.kind == 'ident' for token in tokens)


def _operand_end(tokens: list[Token], start: int) -> int | None:
    """Return the end of a C unary/postfix operand starting at start."""
    if start >= len(tokens):
        return None
    i = start
    if tokens[i].text in ('!', '~', '-', '+', '*', '&'):
        inner = _operand_end(tokens, i + 1)
        return inner
    token = tokens[i]
    if token.text == '(':
        close = _matching(tokens, i, '(', ')')
        inside = tokens[i + 1:close]
        next_token = tokens[close + 1] if close + 1 < len(tokens) else None
        if next_token is not None and _is_type_like(inside) and (
                next_token.kind in ('ident', 'number', 'string', 'char')
                or next_token.text in ('(', '&', '*', '!', '~')):
            # Nested cast: include the operand that the inner cast applies to.
            inner_end = _operand_end(tokens, close + 1)
            if inner_end is not None:
                i = inner_end
            else:
                i = close + 1
        else:
            i = close + 1
    elif token.text == '[':
        i = _matching(tokens, i, '[', ']') + 1
    elif token.kind in ('ident', 'number', 'string', 'char'):
        i += 1
    else:
        return None
    while i < len(tokens):
        token = tokens[i]
        if token.text == '(':
            i = _matching(tokens, i, '(', ')') + 1
        elif token.text == '[':
            i = _matching(tokens, i, '[', ']') + 1
        elif token.text in ('.', '->') and i + 1 < len(tokens) and tokens[i + 1].kind == 'ident':
            i += 2
        else:
            break
    return i


def _cast_conversion(inside: list[Token], operand: str) -> str:
    """Translate a C cast to a Blood conversion or structural placeholder."""
    words = [t.text for t in inside if t.text not in ('const', 'volatile', 'register', 'static')]
    if any(t.text in ('struct', 'union', 'enum') for t in inside) or '*' in words:
        return operand
    c_type = ' '.join(words)
    btype = _SCALAR_TYPES.get(c_type)
    if btype is None or btype == '()':
        return operand
    if btype == 'bool':
        return f'({operand}) != 0'
    return f'({operand}).to_{btype}()'


def _rewrite_casts(tokens: list[Token]) -> tuple[list[Token], bool]:
    """Replace supported C casts with Blood conversions; reject compound literals."""
    out: list[Token] = []
    i = 0
    while i < len(tokens):
        token = tokens[i]
        if token.text == '(':
            close = _matching(tokens, i, '(', ')')
            if close < len(tokens):
                inside = tokens[i + 1:close]
                next_token = tokens[close + 1] if close + 1 < len(tokens) else None
                if (next_token is not None and _is_type_like(inside)
                        and not (i > 0 and tokens[i - 1].kind == 'ident')):
                    starts_operand = (
                        next_token.kind in ('ident', 'number', 'string', 'char')
                        or next_token.text in ('(', '&', '*', '!', '~')
                        or (_strong_type_like(inside) and next_token.text in ('-', '+'))
                    )
                    if starts_operand:
                        end = _operand_end(tokens, close + 1)
                        if end is not None:
                            operand_text, operand_review = _expr(tokens[close + 1:end])
                            if operand_review:
                                return tokens, True
                            converted = _cast_conversion(inside, operand_text)
                            out.append(Token(converted, 'raw', token.line))
                            i = end
                            continue
                    elif next_token.text == '{':
                        return tokens, True
        out.append(token)
        i += 1
    return out, False
def _strong_type_like(tokens: list[Token]) -> bool:
    return any(token.text == '*' or token.text in _C_TYPE_WORDS or token.text.endswith('_t')
               for token in tokens)


def _expr(tokens: list[Token]) -> tuple[str, bool]:
    """Translate a C expression from tokens. Return (Blood text, needs review)."""
    if not tokens:
        return '', False
    # Adjacent C string literals concatenate.
    merged: list[Token] = []
    for token in tokens:
        if (merged and token.kind == 'string' and merged[-1].kind == 'string'):
            prev = merged[-1]
            merged[-1] = Token(prev.text[:-1] + token.text[1:], 'string', prev.line)
        else:
            merged.append(token)
    tokens = merged
    # Translate a top-level C ternary into a Blood if-expression.
    depth = 0
    question = None
    colon = None
    nested_question = 0
    for index, token in enumerate(tokens):
        if token.text in ('(', '[', '{'):
            depth += 1
        elif token.text in (')', ']', '}'):
            depth = max(0, depth - 1)
        elif depth == 0 and token.text == '?':
            if question is None:
                question = index
                nested_question = 1
            else:
                nested_question += 1
        elif depth == 0 and token.text == ':' and question is not None:
            nested_question -= 1
            if nested_question == 0:
                colon = index
                break
    if question is not None and colon is not None:
        cond_text, cond_review = _expr(tokens[:question])
        then_text, then_review = _expr(tokens[question + 1:colon])
        else_text, else_review = _expr(tokens[colon + 1:])
        if cond_review or then_review or else_review:
            return _tokens_text(tokens), True
        return f'(if {cond_text} {{ {then_text} }} else {{ {else_text} }})', False
    # Drop C unary plus: `+x` is the same value as `x`.
    filtered: list[Token] = []
    for token in tokens:
        if token.text == '+':
            prev = filtered[-1].text if filtered else None
            if prev is None or prev in (_UNARY_EXPR_START | {'!', '~'}):
                continue
        filtered.append(token)
    tokens = filtered
    tokens, cast_review = _rewrite_casts(tokens)
    todo = cast_review
    if any(t.text in ('++', '--', 'sizeof', '?', '{', '}', ';') for t in tokens):
        todo = True
    if any(t.text in ('__extension__', '__attribute__', '__asm', 'asm', '__typeof__', 'typeof')
           or t.text.startswith('__builtin_',) for t in tokens):
        todo = True
    if any(t.text in _C_TYPE_WORDS for t in tokens):
        todo = True
    if len(_split_top(tokens, ',')) > 1:
        todo = True
    # Unary address-of / dereference cannot be represented mechanically.
    unary_prev = _UNARY_EXPR_START | {'!', '~'}
    for i, token in enumerate(tokens):
        if token.text in ('&', '*'):
            if i == 0 or tokens[i - 1].text in unary_prev:
                todo = True
    # C casts and compound literals: `(type)operand` or `(type){...}`.
    for i, token in enumerate(tokens):
        if token.text != '(':
            continue
        close = _matching(tokens, i, '(', ')')
        if close >= len(tokens):
            continue
        inside = tokens[i + 1:close]
        next_token = tokens[close + 1] if close + 1 < len(tokens) else None
        if next_token is None:
            continue
        if not _is_type_like(inside):
            continue
        if i > 0 and tokens[i - 1].kind == 'ident':
            continue
        starts_operand = (
            next_token.kind in ('ident', 'number', 'string', 'char')
            or next_token.text in ('(', '{', '&', '*', '!', '~')
            or (_strong_type_like(inside) and next_token.text in ('-', '+'))
        )
        if starts_operand:
            todo = True
        elif next_token.text in ('-', '+') and _strong_type_like(inside):
            todo = True
    # Adjacent operands indicate an unexpanded C macro or an unusable prefix
    # (`L "..."`, `HALO2(...)` after a condition) rather than Blood syntax.
    for prev, cur in zip(tokens, tokens[1:]):
        prev_operand = prev.kind in ('ident', 'number', 'string', 'char') or prev.text in (')', ']')
        cur_operand = cur.kind in ('ident', 'number', 'string', 'char')
        if prev_operand and cur_operand:
            todo = True
        if prev.kind == 'ident' and cur.text == '(':
            # Calls are fine, but `if (...)`-level keywords are not expressions.
            pass
        if prev.text in (')', ']') and cur.text in ('(', '['):
            todo = True
    # Any character or string literal Blood cannot represent faithfully.
    for token in tokens:
        if token.kind == 'char':
            _, bad = _char_literal(token.text)
            todo = todo or bad
        elif token.kind == 'string':
            _, bad = _string_literal(token.text)
            todo = todo or bad
    if todo:
        return _tokens_text(tokens), True
    out: list[str] = []
    prev_text: str | None = None
    prev_kind: str | None = None
    for i, token in enumerate(tokens):
        text = token.text
        kind = token.kind
        if token.kind == 'number':
            text = _number(text)
        elif token.kind == 'char':
            text, _ = _char_literal(token.text)
        elif token.kind == 'string':
            text, _ = _string_literal(token.text)
        elif text in ('TRUE', 'FALSE'):
            text = 'true' if text == 'TRUE' else 'false'
            kind = 'ident'
        elif text == 'NULL':
            text = '0'
        elif text == '->':
            text = '.'
            kind = 'punct'
        elif token.kind == 'ident' and text not in ('true', 'false'):
            text = _ident(text)
        if prev_text is None:
            out.append(text)
        else:
            p = prev_text
            if p in ('(', '['):
                space = False
            elif text in (')', ']', ',', ';', '.'):
                space = False
            elif text == '(':
                space = not (prev_kind == 'ident' or p in (')', ']', '!', '~'))
            elif text == '[':
                space = False
            elif text == '.':
                space = False
            elif p == '.':
                space = False
            elif text == ',':
                space = False
            elif p == ',':
                space = True
            elif p in _BINARY_OPS or text in _BINARY_OPS:
                space = True
            elif p in ('!', '~'):
                space = False
            elif p == '-' and (i < 2 or tokens[i - 2].text in unary_prev):
                space = False
            elif text in ('!', '~'):
                space = True
            else:
                space = True
            if space:
                out.append(' ')
            out.append(text)
        prev_text, prev_kind = text, kind
    return ''.join(out), False


def _statement_end(tokens: list[Token], start: int) -> int:
    """Return index just past a statement beginning at start."""
    if start >= len(tokens):
        return len(tokens)
    if tokens[start].text == '{':
        return _matching(tokens, start, '{', '}') + 1
    depth = 0
    i = start
    while i < len(tokens):
        t = tokens[i].text
        if t in ('(', '['):
            depth += 1
        elif t in (')', ']'):
            depth = max(0, depth - 1)
        elif t == ';' and depth == 0:
            return i + 1
        elif t == '{' and depth == 0:
            # Compound statement without a terminating semicolon (if/while/etc.).
            close = _matching(tokens, i, '{', '}')
            end = close + 1
            if end < len(tokens) and tokens[end].text == 'else':
                end = _statement_end(tokens, end + 1)
            return end
        i += 1
    return len(tokens)


def _control_condition(tokens: list[Token], start: int) -> tuple[list[Token], int]:
    """Read '(' condition ')' after a keyword at start."""
    if start >= len(tokens) or tokens[start].text != '(':
        return [], start
    close = _matching(tokens, start, '(', ')')
    return tokens[start + 1:close], close + 1


_DECL_TYPE_TOKENS = set(_SCALAR_TYPES) | {
    'unsigned', 'signed', 'long', 'short', 'int', 'char', 'float', 'double',
    'bool', 'boolean', 'byte', 'word', 'real', 'void', 'struct', 'union', 'enum',
}
_DECL_QUALIFIERS = {'static', 'const', 'volatile', 'register', 'extern'}


def _parse_declarations(statement: list[Token]) -> list[tuple[str, str, str | None, bool, str]] | None:
    """Parse one or more C declarations.

    Returns (name, c_type, init_text, review, source_text) for each declarator.
    """
    if not statement:
        return None
    parts = _split_top(statement, ',')
    if not parts or not parts[0]:
        return None
    first = parts[0]
    i = 0
    while i < len(first) and first[i].text in _DECL_QUALIFIERS:
        i += 1
    if i >= len(first) or first[i].kind != 'ident':
        return None
    type_parts: list[str] = []
    if first[i].text in ('struct', 'union', 'enum'):
        if i + 1 >= len(first) or first[i + 1].kind != 'ident':
            return None
        type_parts = [first[i].text, first[i + 1].text]
        i += 2
    elif first[i].text in _DECL_TYPE_TOKENS:
        while i < len(first) and first[i].text in _DECL_TYPE_TOKENS:
            type_parts.append(first[i].text)
            i += 1
    else:
        if i + 1 >= len(first):
            return None
        next_text = first[i + 1].text
        if next_text not in ('*',) and first[i + 1].kind != 'ident' and next_text not in _DECL_QUALIFIERS:
            return None
        type_parts.append(first[i].text)
        i += 1
    base_type = ' '.join(type_parts)
    results: list[tuple[str, str, str | None, bool, str]] = []

    def parse_declarator(declarator: list[Token], source_prefix: str) -> bool:
        j = 0
        pointers = 0
        while j < len(declarator) and declarator[j].text in ('*',) + tuple(_DECL_QUALIFIERS):
            if declarator[j].text == '*':
                pointers += 1
            j += 1
        if j >= len(declarator) or declarator[j].kind != 'ident':
            return False
        name = declarator[j].text
        j += 1
        while j < len(declarator) and declarator[j].text == '[':
            close = _matching(declarator, j, '[', ']')
            pointers += 1
            j = close + 1
        c_type = ' '.join([base_type] + ['*'] * pointers)
        name = _ident(name)
        source_text = source_prefix + _tokens_text(declarator)
        if j == len(declarator):
            results.append((name, c_type, None, False, source_text))
            return True
        if declarator[j].text != '=':
            results.append((name, c_type, _tokens_text(declarator), True, source_text))
            return True
        init_tokens = declarator[j + 1:]
        if len(_split_top(init_tokens, ',')) > 1:
            results.append((name, c_type, _tokens_text(declarator), True, source_text))
            return True
        value, review = _expr(init_tokens)
        results.append((name, c_type, value, review, source_text))
        return True

    if not parse_declarator(first[i:], (' '.join(type_parts) + ' ')):
        return None
    for part in parts[1:]:
        if not part:
            return None
        if not parse_declarator(part, base_type + ' '):
            return None
    return results


def _parse_declaration(statement: list[Token]) -> tuple[str, str, str | None, bool] | None:
    """Compatibility wrapper for single declarators."""
    parsed = _parse_declarations(statement)
    if parsed is None or len(parsed) != 1:
        return None
    name, c_type, init_text, review, _ = parsed[0]
    return name, c_type, init_text, review


def _default_value(btype: str) -> str:
    if btype == 'bool':
        return 'false'
    if btype == 'f32':
        return '0.0f32'
    if btype == 'f64':
        return '0.0f64'
    if btype == '()':
        return '()'
    return '0'


def _simple_place(tokens: list[Token]) -> bool:
    """True when tokens are a local/field/element place (not an expression)."""
    if not tokens or tokens[0].kind != 'ident':
        return False
    i = 1
    while i < len(tokens):
        if tokens[i].text in ('.', '->') and i + 1 < len(tokens) and tokens[i + 1].kind == 'ident':
            i += 2
        elif tokens[i].text == '[':
            i = _matching(tokens, i, '[', ']') + 1
        else:
            return False
    return True


def _increment_assignment(statement: list[Token]) -> str | None:
    """Translate a standalone C `x++`/`++x`/`x--`/`--x` into `x += 1`."""
    if len(statement) < 2:
        return None
    if statement[0].text in ('++', '--'):
        operator = statement[0].text
        target = statement[1:]
    elif statement[-1].text in ('++', '--'):
        operator = statement[-1].text
        target = statement[:-1]
    else:
        return None
    if not target or not _simple_place(target):
        return None
    target_text, target_review = _expr(target)
    if target_review:
        return None
    return f'{target_text} {"+=" if operator == "++" else "-="} 1'


def translate_body(body: str, indent: int = 1) -> tuple[list[str], bool]:
    tokens = _tokenize(body)
    lines, review = _translate_statements(tokens, indent)
    return lines, review


def _translate_statements(tokens: list[Token], indent: int) -> tuple[list[str], bool]:
    lines: list[str] = []
    review = False
    pad = '    ' * indent

    def add_comment(text: str) -> None:
        nonlocal review
        review = True
        lines.append(f'{pad}// TODO translate C: {text}'.rstrip())

    def add_block(prefix: str, body_lines: list[str], suffix: str = '') -> None:
        lines.append(f'{pad}{prefix} {{')
        lines.extend(body_lines)
        lines.append(f'{pad}}}{suffix}')

    i = 0
    n = len(tokens)
    while i < n:
        token = tokens[i]
        if token.text == ';':
            i += 1
            continue
        if token.text == '{':
            close = _matching(tokens, i, '{', '}')
            inner, inner_review = _translate_statements(tokens[i + 1:close], indent)
            lines.extend(inner)
            review = review or inner_review
            i = close + 1
            continue
        if token.text == 'if':
            cond_tokens, pos = _control_condition(tokens, i + 1)
            if not cond_tokens:
                end = _statement_end(tokens, i + 1)
                add_comment(_tokens_text(tokens[i:end]))
                i = end
                continue
            cond, cond_review = _expr(cond_tokens)
            if cond_review:
                end = _statement_end(tokens, i + 1)
                # Include a following else in the skipped construct.
                if end < n and tokens[end].text == 'else':
                    end = _statement_end(tokens, end + 1)
                add_comment(_tokens_text(tokens[i:end]))
                i = end
                continue
            body_start = pos
            body_end = _statement_end(tokens, body_start)
            if body_start < n and tokens[body_start].text == '{':
                close = _matching(tokens, body_start, '{', '}')
                body_lines, body_review = _translate_statements(tokens[body_start + 1:close], indent + 1)
                end = close + 1
            else:
                body_lines, body_review = _translate_statements(tokens[body_start:body_end], indent + 1)
                end = body_end
            lines.append(f'{pad}if {cond} {{')
            lines.extend(body_lines)
            lines.append(f'{pad}}}')
            review = review or body_review
            # Handle else / else if chains.
            while end < n and tokens[end].text == 'else':
                if end + 1 < n and tokens[end + 1].text == 'if':
                    else_cond, else_pos = _control_condition(tokens, end + 2)
                    else_cond_text, else_cond_review = _expr(else_cond)
                    if else_cond_review:
                        add_comment(_tokens_text(tokens[end:]))
                        end = n
                        break
                    if else_pos < n and tokens[else_pos].text == '{':
                        close = _matching(tokens, else_pos, '{', '}')
                        else_lines, else_review = _translate_statements(tokens[else_pos + 1:close], indent + 1)
                        end = close + 1
                    else:
                        else_end = _statement_end(tokens, else_pos)
                        else_lines, else_review = _translate_statements(tokens[else_pos:else_end], indent + 1)
                        end = else_end
                    lines.append(f'{pad}else if {else_cond_text} {{')
                    lines.extend(else_lines)
                    lines.append(f'{pad}}}')
                    review = review or else_review
                    continue
                if end + 1 < n and tokens[end + 1].text == '{':
                    close = _matching(tokens, end + 1, '{', '}')
                    else_lines, else_review = _translate_statements(tokens[end + 2:close], indent + 1)
                    end = close + 1
                else:
                    else_end = _statement_end(tokens, end + 1)
                    else_lines, else_review = _translate_statements(tokens[end + 1:else_end], indent + 1)
                    end = else_end
                lines.append(f'{pad}else {{')
                lines.extend(else_lines)
                lines.append(f'{pad}}}')
                review = review or else_review
                break
            i = end
            continue
        if token.text == 'while':
            cond_tokens, pos = _control_condition(tokens, i + 1)
            cond, cond_review = _expr(cond_tokens)
            if not cond_tokens or cond_review:
                end = _statement_end(tokens, i + 1)
                add_comment(_tokens_text(tokens[i:end]))
                i = end
                continue
            if pos < n and tokens[pos].text == '{':
                close = _matching(tokens, pos, '{', '}')
                body_lines, body_review = _translate_statements(tokens[pos + 1:close], indent + 1)
                end = close + 1
            else:
                end = _statement_end(tokens, pos)
                body_lines, body_review = _translate_statements(tokens[pos:end], indent + 1)
            lines.append(f'{pad}while {cond} {{')
            lines.extend(body_lines)
            lines.append(f'{pad}}}')
            review = review or body_review
            i = end
            continue
        if token.text == 'for':
            end = _statement_end(tokens, i)
            if i + 1 >= n or tokens[i + 1].text != '(':
                add_comment(_tokens_text(tokens[i:end]))
                i = end
                continue
            close_header = _matching(tokens, i + 1, '(', ')')
            header = tokens[i + 2:close_header]
            header_parts = _split_top(header, ';')
            if len(header_parts) != 3:
                add_comment(_tokens_text(tokens[i:end]))
                i = end
                continue
            init_tokens, cond_tokens, step_tokens = header_parts
            bad = False
            init_lines: list[str] = []
            if init_tokens:
                if _parse_declarations(init_tokens) is not None:
                    init_lines, _ = _translate_statements(
                        [*init_tokens, Token(';', 'punct', token.line)], indent)
                    if any('TODO translate C' in line for line in init_lines):
                        bad = True
                else:
                    init_text, init_review = _expr(init_tokens)
                    if init_review:
                        bad = True
                    else:
                        init_lines = [f'{pad}{init_text}']
            if cond_tokens:
                cond_text, cond_review = _expr(cond_tokens)
                if cond_review:
                    bad = True
            else:
                cond_text = 'true'
            step_lines: list[str] = []
            if step_tokens:
                for step_part in _split_top(step_tokens, ','):
                    if not step_part:
                        continue
                    step_inc = _increment_assignment(step_part)
                    if step_inc is not None:
                        step_lines.append(f'{pad}    {step_inc}')
                        continue
                    step_text, step_review = _expr(step_part)
                    if step_review:
                        bad = True
                        break
                    step_lines.append(f'{pad}    {step_text}')
            body_start = close_header + 1
            body_end = _statement_end(tokens, body_start)
            body_tokens = (tokens[body_start + 1:_matching(tokens, body_start, '{', '}')]
                           if body_start < n and tokens[body_start].text == '{'
                           else tokens[body_start:body_end])
            if any(item.text == 'continue' for item in body_tokens):
                bad = True
            if bad:
                add_comment(_tokens_text(tokens[i:end]))
                i = end
                continue
            body_lines, body_review = _translate_statements(body_tokens, indent + 1)
            lines.extend(init_lines)
            lines.append(f'{pad}while {cond_text} {{')
            lines.extend(body_lines)
            lines.extend(step_lines)
            lines.append(f'{pad}}}')
            review = review or body_review
            i = body_end
            continue
        if token.text in ('switch', 'do', 'goto'):
            end = _statement_end(tokens, i)
            add_comment(_tokens_text(tokens[i:end]))
            i = end
            continue
        if token.text in ('break', 'continue'):
            end = _statement_end(tokens, i)
            lines.append(f'{pad}{token.text}')
            i = end
            continue
        if (token.kind == 'ident' and i + 1 < n and tokens[i + 1].text == ':'
                and (i == 0 or tokens[i - 1].text in (';', '{', '}'))):
            # C labels are only jump targets and `goto` is not translated.
            lines.append(f'{pad}// C label: {token.text}')
            i += 2
            continue
        if token.text == 'return':
            end = _statement_end(tokens, i)
            stmt = tokens[i + 1:end]
            if stmt and stmt[-1].text == ';':
                stmt = stmt[:-1]
            value, value_review = _expr(stmt)
            if value_review:
                add_comment(_tokens_text(tokens[i:end]))
            else:
                lines.append(f'{pad}return' + (f' {value}' if value else ''))
            review = review or value_review
            i = end
            continue
        # Ordinary statement/declaration ending at ';' or a compound block.
        end = _statement_end(tokens, i)
        stmt = tokens[i:end]
        if stmt and stmt[-1].text == ';':
            stmt = stmt[:-1]
        if not stmt:
            i = end
            continue
        declarations = _parse_declarations(stmt)
        if declarations is not None:
            for name, c_type, init_text, decl_review, source_text in declarations:
                if decl_review:
                    add_comment(source_text)
                    continue
                btype, type_review, note = blood_type(c_type)
                # Pointer and unknown struct/typedef locals stay as opaque u64
                # handles, matching the pointer-parameter placeholder model.
                if type_review:
                    btype = 'u64'
                value = _default_value(btype) if init_text is None else init_text
                lines.append(f'{pad}let {name}: {btype} = {value}')
                review = review or type_review or init_text is None
            i = end
            continue
        increment = _increment_assignment(stmt)
        if increment is not None:
            lines.append(f'{pad}{increment}')
            i = end
            continue
        top_assignment = None
        depth = 0
        for index, item in enumerate(stmt):
            if item.text in ('(', '['):
                depth += 1
            elif item.text in (')', ']'):
                depth = max(0, depth - 1)
            elif depth == 0 and item.text in ('=', '+=', '-=', '*=', '/=', '%=', '&=', '|=', '^=', '<<=', '>>='):
                top_assignment = index
                break
        if top_assignment is not None and any(item.text == '(' for item in stmt[:top_assignment]):
            value, value_review = _tokens_text(stmt), True
        else:
            value, value_review = _expr(stmt)
        if value_review:
            add_comment(_tokens_text(tokens[i:end]))
        else:
            lines.append(f'{pad}{value}')
        review = review or value_review
        i = end
    return lines, review


def translate_function(function: CFunction) -> tuple[list[str], bool]:
    result_type, result_review, result_note = blood_type(function.return_type)
    params, params_review, param_notes = blood_parameters(function.parameters)
    body_lines, body_review = translate_body(function.body)
    name = _ident(function.name)
    signature = f'pub fn {name}({", ".join(params)}) -> {result_type} {{'
    notes = ([result_note] if result_note else []) + param_notes
    prefix: list[str] = []
    if result_review or params_review or notes:
        detail = ', '.join(dict.fromkeys(notes)) if notes else 'unsupported type'
        prefix.append(f'// TODO review signature for {name} (C line {function.line}): {detail}')
    return [*prefix, signature, *body_lines, '}'], result_review or params_review or body_review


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
    parser = argparse.ArgumentParser(description=(__doc__ or '').splitlines()[0])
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
