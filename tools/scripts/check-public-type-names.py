#!/usr/bin/env python3
"""Check literal project-owned class and scoped-enum names in tracked source trees.

This is a deliberately narrow migration guard, not a C++ parser. It ignores
preprocessor directives and qualified external declarations.
Recognizes the explicit unknown-object generation macro; use compiler-aware
naming checks for other expansions and the other rules.
"""
import argparse
from pathlib import Path
import re
import sys


# Consume comments, literals and preprocessor lines before tokenizing identifiers.
# The final alternative retains punctuation for declaration recognition.
TOKEN = re.compile(
    r'^[ \t]*\#(?:[^\n\\]|\\[^\n]|\\\n)*(?:\n|$)'
    r'|//[^\n]*|/\*[\s\S]*?\*/'
    r'|(?:u8|u|U|L)?R"([^()\\\s]{0,16})\([\s\S]*?\)\1"'
    r'|(?:u8|u|U|L)?"(?:\\.|[^"\\\n])*"'
    r"|(?:u8|u|U|L)?'(?:\\.|[^'\\])*'"
    r"|[0-9][A-Za-z0-9_]*(?:'[A-Za-z0-9_]+)*"
    r'|[A-Za-z_]\w*|::|\[\[|\]\]|[^\s]',
    re.MULTILINE,
)
IDENTIFIER = re.compile(r'[A-Za-z_]\w*\Z')
CLASS_NAME = re.compile(r'C[A-Z0-9][A-Za-z0-9]*\Z')
ENUM_NAME = re.compile(r'[A-Z][A-Za-z0-9]*\Z')
ENUMERATOR_NAME = re.compile(r'[A-Z][A-Z0-9]*(?:_[A-Z0-9]+)*\Z')
HEADER_ROOTS = ('include/lo6rs', 'embedded/ilcpl/include/ilcpl')
# The temporary Boost.Any replacement intentionally mirrors std::any.
EXCEPTIONS = {('include/lo6rs/memory/any.hpp', 'any'),
              ('src/ncurses.cpp', '_win_st'),
              ('src/script/duktape_api.hpp', 'duk_hthread')}
SOURCE_ROOTS = ('src', 'tests', 'examples', 'benchmarks', 'embedded/ilcpl/tests', 'embedded/ilcpl/src', 'embedded/ilcpl/examples')


def tokens(source: str) -> list[tuple[str, int]]:
    result = []
    for match in TOKEN.finditer(source):
        value = match.group()
        if (value.lstrip().startswith(('#', '//', '/*')) or '"' in value or "'" in value):
            continue
        result.append((value, match.start()))
    return result


def skip_balanced(values: list[str], index: int, opening: str, closing: str) -> int:
    """Return the position after balanced delimiters, or the end on failure."""
    depth = 0
    while index < len(values):
        if values[index] == opening:
            depth += 1
        elif values[index] == closing:
            depth -= 1
            if depth == 0:
                return index + 1
        index += 1
    return index


def violations(source: str) -> list[tuple[int, str]]:
    scanned = tokens(source)
    values = [value for value, _ in scanned]
    errors = []
    for index, keyword in enumerate(values):
        if keyword not in ('class', 'struct', 'union'):
            continue
        if index and values[index - 1] == 'enum':
            continue
        name_at = index + 1
        while name_at < len(values):
            if values[name_at] == '[[':
                name_at = skip_balanced(values, name_at, '[[', ']]')
            elif values[name_at:name_at + 2] == ['alignas', '(']:
                name_at = skip_balanced(values, name_at + 1, '(', ')')
            else:
                break
        if name_at >= len(values) or not IDENTIFIER.fullmatch(values[name_at]):
            continue
        after = name_at + 1
        # Recognize explicitly/partially specialized class declarations.
        if after < len(values) and values[after] == '<':
            after = skip_balanced(values, after, '<', '>')
        while after < len(values) and values[after] == '[[':
            after = skip_balanced(values, after, '[[', ']]')
        # This excludes template parameters, elaborated type uses, and
        # qualified external declarations (class some_namespace::Type).
        if after >= len(values) or values[after] not in ('{', ':', ';', 'final'):
            continue
        name, offset = scanned[name_at]
        if not CLASS_NAME.fullmatch(name):
            errors.append((source.count('\n', 0, offset) + 1, name))
    return errors


def enum_violations(source: str) -> list[tuple[int, str, str]]:
    """Check literal scoped-enum declarations, including nested definitions.

    The lexer ignores comments, literals and preprocessor directives. Skip
    balanced initializer expressions rather than treating their commas as
    enumerator separators. Template arguments are recognized conservatively;
    this is not a replacement for compiler-aware checks of arbitrary C++.
    """
    scanned = tokens(source)
    values = [value for value, _ in scanned]
    errors = []

    def report(index: int, pattern: re.Pattern, rule: str) -> None:
        name, offset = scanned[index]
        if not pattern.fullmatch(name):
            errors.append((source.count('\n', 0, offset) + 1, name, rule))

    delimiters = {'(': ')', '[': ']', '{': '}', '[[': ']]'}
    for index, keyword in enumerate(values[:-2]):
        if keyword != 'enum' or values[index + 1] not in ('class', 'struct'):
            continue
        name_at = index + 2
        while name_at < len(values) and values[name_at] == '[[':
            name_at = skip_balanced(values, name_at, '[[', ']]')
        if name_at >= len(values) or not IDENTIFIER.fullmatch(values[name_at]):
            continue
        cursor = name_at + 1
        while cursor < len(values) and values[cursor] == '[[':
            cursor = skip_balanced(values, cursor, '[[', ']]')
        if cursor >= len(values) or values[cursor] not in (':', '{', ';'):
            continue
        report(name_at, ENUM_NAME, 'PascalCase')
        while cursor < len(values) and values[cursor] not in ('{', ';'):
            opening = values[cursor]
            if opening in delimiters:
                cursor = skip_balanced(values, cursor, opening, delimiters[opening])
            else:
                cursor += 1
        if cursor >= len(values) or values[cursor] != '{':
            continue
        cursor += 1
        expect_name = True
        while cursor < len(values) and values[cursor] != '}':
            value = values[cursor]
            if value == ',':
                expect_name = True
            elif expect_name and IDENTIFIER.fullmatch(value):
                # A macro invocation is not a literal enumerator declaration.
                if cursor + 1 < len(values) and values[cursor + 1] != '(':
                    report(cursor, ENUMERATOR_NAME, 'UPPER_SNAKE_CASE')
                expect_name = False
            elif value in delimiters:
                cursor = skip_balanced(values, cursor, value, delimiters[value])
                continue
            elif (value == '<' and cursor > 0 and cursor + 1 < len(values)
                  and IDENTIFIER.fullmatch(values[cursor - 1])
                  and values[cursor + 1] != '<'):
                # A template-id can contain commas. Require a closing angle
                # bracket with a plausible following token; do not consume an
                # enum's closing brace when '<' is a comparison.
                end = cursor + 1
                depth = 1
                while end < len(values) and values[end] != '}':
                    token = values[end]
                    if token in delimiters:
                        end = skip_balanced(values, end, token, delimiters[token])
                        continue
                    if token == '<':
                        depth += 1
                    elif token == '>':
                        depth -= 1
                        if depth == 0:
                            break
                    end += 1
                if (depth == 0 and end + 1 < len(values)
                        and values[end + 1] in ('(', '{', '::', '[', ',', '}', ')')):
                    cursor = end + 1
                    continue
            cursor += 1
    return errors


def generated_type_violations(source: str) -> list[tuple[int, str]]:
    """Recognize the placeholder type passed to the known generation macros."""
    scanned = tokens(source)
    values = [value for value, _ in scanned]
    errors = []
    for index, token in enumerate(values):
        if token not in ('LO6RS_DEFINE_UNKNOWN_OBJECT', 'LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED'):
            continue
        if values[index + 1:index + 2] != ['(']:
            continue
        cursor = index + 2
        while cursor < len(values) and values[cursor] not in (',', ')'):
            cursor += 1
        if values[cursor:cursor + 1] != [','] or cursor + 1 >= len(values):
            continue
        name, offset = scanned[cursor + 1]
        if IDENTIFIER.fullmatch(name) and not CLASS_NAME.fullmatch(name):
            errors.append((source.count('\n', 0, offset) + 1, name))
    return errors


def macro_violations(source: str, relative: str) -> list[tuple[int, str]]:
    """Check literal macro definitions, not external build-supplied tokens."""
    errors = []
    for match in TOKEN.finditer(source):
        definition = re.match(r"^[ \t]*#\s*define[ \t]+([A-Za-z_]\w*)", match.group())
        if not definition:
            continue
        name = definition[1]
        if name == 'DEFINE_EACH_METHOD_FOR_LO6RS':
            continue  # The documented, scoped consumer method-list protocol.
        if (relative == 'include/lo6rs/reflection/macros.hpp' and name in
                ('LO6RS_DETAIL_RUNTIME_METHOD_required',
                 'LO6RS_DETAIL_RUNTIME_METHOD_fallback_allowed')):
            continue  # Token-pasted from the documented bare policy tokens.
        if not re.fullmatch(r'(?:LO6RS|ILCPL|ALIFE)_[A-Z0-9]+(?:_[A-Z0-9]+)*', name):
            errors.append((source.count('\n', 0, match.start()) + 1, name))
    return errors


def documentation_blocks(source: str):
    """Yield the source and zero-based line offset of fenced C++ examples."""
    fence = None
    block = []
    start = 0
    cpp = False
    for index, line in enumerate(source.splitlines(keepends=True)):
        if fence is None:
            match = re.match(r'^ {0,3}(`{3,}|~{3,})\s*([^\s`~]*)[^\n]*$', line)
            if match:
                fence = match[1]
                cpp = match[2].lower() in ('cpp', 'c++', 'cxx', 'cc')
                start = index + 1
                block = []
        elif re.fullmatch(r' {0,3}' + re.escape(fence[0]) +
                          r'{%d,}\s*' % len(fence), line):
            if cpp:
                yield ''.join(block), start
            fence = None
        elif cpp:
            block.append(line)


def check_documentation(root: Path) -> list[str]:
    errors = []
    paths = {root / 'README.md', root / 'embedded/ilcpl/README.md'}
    for relative in ('docs', 'embedded/ilcpl/docs', 'examples', 'tests', 'embedded/ilcpl/examples', 'embedded/ilcpl/tests'):
        paths.update((root / relative).rglob('*.md'))
    for path in sorted(paths):
        if not path.is_file() or any(path.is_relative_to(root / generated)
                                     for generated in ('docs/api', 'embedded/ilcpl/docs/api', 'docs/notes-local')):
            continue
        relative = path.relative_to(root).as_posix()
        for source, offset in documentation_blocks(path.read_text(encoding='utf-8')):
            for line, name in violations(source) + generated_type_violations(source):
                errors.append(f'{relative}:{offset + line}: {name} must use C + PascalCase')
            for line, name, rule in enum_violations(source):
                errors.append(f'{relative}:{offset + line}: {name} must use {rule}')
            for line, name in macro_violations(source, relative):
                errors.append(f'{relative}:{offset + line}: {name} must use a project-prefixed uppercase macro name')
    return errors


def check(root: Path) -> list[str]:
    errors = []
    for relative in (*HEADER_ROOTS, *SOURCE_ROOTS):
        directory = root / relative
        if not directory.is_dir():
            if relative in HEADER_ROOTS:
                errors.append(f'Missing public header directory: {relative}')
            continue
        headers = sorted(path for path in directory.rglob('*')
                         if path.is_file() and path.suffix in ('.h', '.hpp', '.hh', '.hxx', '.cpp', '.cc', '.cxx'))
        if not headers and relative in HEADER_ROOTS:
            errors.append(f'No public headers found: {relative}')
        for path in headers:
            source = path.read_text(encoding='utf-8')
            relative_path = path.relative_to(root).as_posix()
            for line, name in violations(source) + generated_type_violations(source):
                if (relative_path, name) not in EXCEPTIONS:
                    errors.append(f'{relative_path}:{line}: {name} must use C + PascalCase')
            for line, name, rule in enum_violations(source):
                errors.append(f'{relative_path}:{line}: {name} must use {rule}')
            for line, name in macro_violations(source, relative_path):
                errors.append(f'{relative_path}:{line}: {name} must use a project-prefixed uppercase macro name')
    return errors + check_documentation(root)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path, default=Path(__file__).resolve().parents[2])
    errors = check(parser.parse_args().root)
    for error in errors:
        print(error, file=sys.stderr)
    return int(bool(errors))


if __name__ == '__main__':
    sys.exit(main())
