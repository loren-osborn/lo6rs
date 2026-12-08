#!/usr/bin/env python3
"""Read-only, compiler-derived identifier audit for Clang compilation databases.

The naming policy is broader than this audit. Findings are candidates for
review, not automatic renames: SDK overrides, macro-generated identifiers,
standard traits, dependent templates, and configurations absent from the
compilation database require additional review. A failed parse is reported
as an incomplete audit, never silently counted as a passing translation unit.
Uses the public libclang C API, with no Python package dependency.
"""
import argparse
import csv
import ctypes as ct
from ctypes.util import find_library
import fnmatch
import json
import os
from pathlib import Path
import re
import shlex
import sys

UPPER = re.compile(r"[A-Z][A-Z0-9]*(?:_[A-Z0-9]+)*\Z")
SNAKE = re.compile(r"[a-z][a-z0-9]*(?:_[a-z0-9]+)*\Z")
CAMEL = re.compile(r"[a-z][A-Za-z0-9]*\Z")
PASCAL = re.compile(r"[A-Z][A-Za-z0-9]*\Z")
SMART = re.compile(r"^(?:(?:const|volatile) )*std::(?:unique_ptr|shared_ptr|weak_ptr)<")


# Narrow, reviewed exceptions only. Keep the source path, semantic owner,
# spelling and declaration category together; a coincidentally named member
# elsewhere must still be audited. These are compatibility requirements, not
# a blanket exemption for standard-looking or macro-generated names.
REVIEWED_EXCEPTIONS = {
    ("include/lo6rs/cstring.hpp", "CString", "c_str", "method"),
    ("include/lo6rs/memory.hpp", "CAllocator", "value_type", "alias"),
    ("include/lo6rs/memory.hpp", "CAllocator", "is_always_equal", "alias"),
    ("include/lo6rs/memory.hpp", "CStringHash", "is_transparent", "alias"),
    ("include/lo6rs/resources/policies.hpp", "CStringHash", "is_transparent", "alias"),
    ("include/lo6rs/memory/any.hpp", "memory", "any", "alias"),
    ("include/lo6rs/reflection/method_parameters.hpp", "detail", "RuntimeOverride_required", "global"),
    ("include/lo6rs/reflection/method_parameters.hpp", "detail", "RuntimeOverride_fallback_allowed", "global"),
    ("tests/catalogs.cpp", "COwner", "on_m_model_changing", "method"),
} | {
    ("src/script/duktape_api.hpp", "", name, "alias")
    for name in ("duk_context", "duk_ret_t", "duk_idx_t", "duk_c_function",
                 "duk_alloc_function", "duk_realloc_function", "duk_free_function", "duk_fatal_function")
} | {
    (file, owner, name, "method")
    for file, owner in (("include/lo6rs/memory.hpp", "CProviderResource"),
                        ("tests/resource_collections.cpp", "CFailingResource"))
    for name in ("do_allocate", "do_deallocate", "do_is_equal")
}


def reviewed_exception(file, owner, name, scope):
    return (file, owner, name, scope) in REVIEWED_EXCEPTIONS


STRING = re.compile(r"^(?:(?:const|volatile) )*(?:std::(?:[A-Za-z_]\w*::)*basic_string(?:_view)?<|lo6rs::CString(?:$| ))")
CHAR_POINTER = re.compile(r"^(?:(?:const|volatile) )*char(?: const| volatile)? \*(?:const|volatile| )*$")
SUFFIX = re.compile(r"_(ptr|bool|str|cstr)$")
PREFIX = re.compile(r"^([pbs])(?=[A-Z])")


def type_marker(kind, spelling, reference=False):
    """Classify the canonical referred-to type; char* does not prove termination."""
    if kind == 3:
        return "bool"
    if STRING.match(spelling):
        return "str"
    if reference:
        return ""
    if kind == 101 and CHAR_POINTER.fullmatch(spelling):
        return "char_ptr"
    if kind in (101, 117) or SMART.match(spelling):
        return "ptr"
    return ""


def conforms(name, scope, marker="", named_constant=False):
    """Check spelling and explicit markers, not the usefulness of an omission."""
    if named_constant:
        return bool(UPPER.fullmatch(name))
    allowed = {"char_ptr": {"ptr", "str", "cstr"}}.get(marker, {marker} if marker else set())
    if scope == "local":
        if not SNAKE.fullmatch(name):
            return False
        match = SUFFIX.search(name)
        if not match:
            return True
        base = name[:match.start()]
        return (match.group(1) in allowed and bool(SNAKE.fullmatch(base))
                and not SUFFIX.search(base))
    if scope in ("field", "static", "global"):
        prefix = {"field": "m_", "static": "sm_", "global": "g_"}[scope]
        if not name.startswith(prefix):
            return False
        stem = name[len(prefix):]
        if not CAMEL.fullmatch(stem):
            return False
        if re.match(r"^[pbs]{2,}[A-Z]", stem):
            return False
        match = PREFIX.match(stem)
        if not match:
            return True
        # Prefix spelling is reserved for optional type designations.
        return {"p": "ptr", "b": "bool", "s": "str"}[match.group(1)] in allowed
    if scope == "method":
        return bool(CAMEL.fullmatch(name))
    if scope in ("free_function", "namespace"):
        return bool(SNAKE.fullmatch(name))
    if scope == "alias":
        return bool(PASCAL.fullmatch(name))
    raise ValueError(f"unknown scope: {scope}")


class CXString(ct.Structure):
    _fields_ = [("data", ct.c_void_p), ("flags", ct.c_uint)]


class Cursor(ct.Structure):
    _fields_ = [("kind", ct.c_int), ("xdata", ct.c_int), ("data", ct.c_void_p * 3)]


class Type(ct.Structure):
    _fields_ = [("kind", ct.c_int), ("data", ct.c_void_p * 2)]


class Location(ct.Structure):
    _fields_ = [("ptr_data", ct.c_void_p * 2), ("int_data", ct.c_uint)]


class SourceRange(ct.Structure):
    _fields_ = [("ptr_data", ct.c_void_p * 2), ("begin_int_data", ct.c_uint),
                ("end_int_data", ct.c_uint)]


Visitor = ct.CFUNCTYPE(ct.c_uint, Cursor, Cursor, ct.c_void_p)


class Clang:
    def __init__(self, path):
        lib = ct.CDLL(path)
        self.lib = lib

        def bind(name, result, *args):
            f = getattr(lib, "clang_" + name)
            f.restype, f.argtypes = result, args
            return f

        self.get_string = bind("getCString", ct.c_char_p, CXString)
        self.dispose_string = bind("disposeString", None, CXString)
        self.spelling = bind("getCursorSpelling", CXString, Cursor)
        self.location = bind("getCursorLocation", Location, Cursor)
        self.extent = bind("getCursorExtent", SourceRange, Cursor)
        self.range_start = bind("getRangeStart", Location, SourceRange)
        self.type = bind("getCursorType", Type, Cursor)
        self.canonical = bind("getCanonicalType", Type, Type)
        self.type_spelling = bind("getTypeSpelling", CXString, Type)
        self.pointee = bind("getPointeeType", Type, Type)
        self.const_qualified = bind("isConstQualifiedType", ct.c_uint, Type)
        self.parent = bind("getCursorSemanticParent", Cursor, Cursor)
        self.file_name = bind("getFileName", CXString, ct.c_void_p)
        self.spelling_location = bind("getSpellingLocation", None, Location,
                                      ct.POINTER(ct.c_void_p), ct.POINTER(ct.c_uint),
                                      ct.POINTER(ct.c_uint), ct.POINTER(ct.c_uint))
        self.visit = bind("visitChildren", ct.c_uint, Cursor, Visitor, ct.c_void_p)
        self.create_index = bind("createIndex", ct.c_void_p, ct.c_int, ct.c_int)
        self.dispose_index = bind("disposeIndex", None, ct.c_void_p)
        self.parse = bind("parseTranslationUnit", ct.c_void_p, ct.c_void_p, ct.c_char_p,
                          ct.POINTER(ct.c_char_p), ct.c_int, ct.c_void_p, ct.c_uint, ct.c_uint)
        self.root_cursor = bind("getTranslationUnitCursor", Cursor, ct.c_void_p)
        self.dispose_tu = bind("disposeTranslationUnit", None, ct.c_void_p)
        self.num_diagnostics = bind("getNumDiagnostics", ct.c_uint, ct.c_void_p)
        self.diagnostic = bind("getDiagnostic", ct.c_void_p, ct.c_void_p, ct.c_uint)
        self.severity = bind("getDiagnosticSeverity", ct.c_int, ct.c_void_p)
        self.diagnostic_spelling = bind("getDiagnosticSpelling", CXString, ct.c_void_p)
        self.dispose_diagnostic = bind("disposeDiagnostic", None, ct.c_void_p)

    def string(self, value):
        try:
            raw = self.get_string(value)
            return raw.decode(errors="replace") if raw else ""
        finally:
            self.dispose_string(value)


def compiler_args(command, source, resource_dir=None):
    """Retain source configuration; strip output and dependency-file arguments."""
    args = command.get("arguments") or shlex.split(command["command"])
    result = []
    i = 1
    while i < len(args):
        arg = args[i]
        if arg in ("-o", "-MT", "-MF", "-MQ"):
            if i + 1 == len(args):
                raise ValueError(f"missing argument for {arg}")
            i += 2
            continue
        if arg not in ("-c", "-MD", "-MMD", "-MP") and arg != command["file"]:
            if not (not arg.startswith("-") and
                    (Path(command["directory"]) / arg).resolve() == source):
                result.append(arg)
        i += 1
    if resource_dir:
        result.append(f"-resource-dir={resource_dir}")
    return result


def audit(clang, index, root, command, source, args, include_exceptions=False):
    findings = set()
    file_cache = {}
    lines = {}
    contents = {}
    errors = []
    old_cwd = Path.cwd()
    array = (ct.c_char_p * len(args))(*(os.fsencode(arg) for arg in args))
    os.chdir(command["directory"])
    try:
        tu = clang.parse(index, os.fsencode(source), array, len(args), None, 0, 0)
        if not tu:
            return findings, ["libclang could not parse the translation unit"]
        try:
            for i in range(clang.num_diagnostics(tu)):
                diagnostic = clang.diagnostic(tu, i)
                try:
                    if clang.severity(diagnostic) >= 3:
                        errors.append(clang.string(clang.diagnostic_spelling(diagnostic)))
                finally:
                    clang.dispose_diagnostic(diagnostic)
            if errors:
                return findings, errors

            @Visitor
            def visit(cursor, _parent, _data):
                try:
                    k = cursor.kind
                    location = clang.location(cursor)
                    f, line, col, offset = ct.c_void_p(), ct.c_uint(), ct.c_uint(), ct.c_uint()
                    clang.spelling_location(location, ct.byref(f), ct.byref(line),
                                            ct.byref(col), ct.byref(offset))
                    if not f.value:
                        return 2  # Recurse into implicit containers.
                    if f.value not in file_cache:
                        path = Path(clang.string(clang.file_name(f))).resolve()
                        file_cache[f.value] = path if path.is_relative_to(root) else None
                    path = file_cache[f.value]
                    if path is None:
                        return 1  # Do not descend into external SDK declarations.
                    if k not in (6, 8, 9, 10, 20, 21, 22, 30, 36):
                        return 2
                    name = clang.string(clang.spelling(cursor))
                    if not re.fullmatch(r"[A-Za-z_]\w*", name):
                        return 2  # Anonymous declarations and operators.
                    parent = clang.parent(cursor)
                    pk = parent.kind
                    native = clang.type(cursor)
                    spelling = clang.string(clang.type_spelling(native))
                    if path not in lines:
                        contents[path] = path.read_bytes()
                        lines[path] = contents[path].decode("utf-8").splitlines()
                    source_line = lines[path][line.value - 1] if 0 < line.value <= len(lines[path]) else ""
                    marker = ""
                    constant = False
                    if k in (6, 9, 10):
                        t = clang.canonical(native)
                        reference = t.kind in (103, 104)
                        if reference:
                            t = clang.canonical(clang.pointee(t))
                        marker = type_marker(t.kind, clang.string(clang.type_spelling(t)), reference)
                        scope = "field" if k == 6 else "local"
                        if k == 9 and pk in (2, 3, 4, 5, 31, 32):
                            scope = "static"
                        elif k == 9 and pk in (22, 300, 350):
                            scope = "global"
                        # Examine the declaration prefix, not the entire source line.
                        # This handles multiline declarations and avoids treating the
                        # next variable on a shared line as constexpr. Macro spelling
                        # locations can differ; only inspect a contiguous same-file range.
                        decl_prefix = b""
                        if k == 9:
                            start = clang.range_start(clang.extent(cursor))
                            sf, sl, sc, so = (ct.c_void_p(), ct.c_uint(), ct.c_uint(), ct.c_uint())
                            clang.spelling_location(start, ct.byref(sf), ct.byref(sl),
                                                    ct.byref(sc), ct.byref(so))
                            if sf.value == f.value and so.value <= offset.value:
                                decl_prefix = contents[path][so.value:offset.value]
                        # A multi-declarator statement shares its declaration
                        # specifiers. For a later VarDecl, inspect the prefix of
                        # the first declaration, not any previous initializer.
                        if k == 9 and _parent.kind == 231:  # CXCursor_DeclStmt
                            first_prefix = []

                            @Visitor
                            def first_variable(child, _owner, _state):
                                if child.kind != 9:
                                    return 1
                                begin = clang.range_start(clang.extent(child))
                                end = clang.location(child)
                                bf, bl, bc, bo = (ct.c_void_p(), ct.c_uint(), ct.c_uint(), ct.c_uint())
                                ef, el, ec, eo = (ct.c_void_p(), ct.c_uint(), ct.c_uint(), ct.c_uint())
                                clang.spelling_location(begin, ct.byref(bf), ct.byref(bl), ct.byref(bc), ct.byref(bo))
                                clang.spelling_location(end, ct.byref(ef), ct.byref(el), ct.byref(ec), ct.byref(eo))
                                if bf.value == ef.value == f.value and bo.value <= eo.value:
                                    first_prefix.append(contents[path][bo.value:eo.value])
                                return 0

                            clang.visit(_parent, first_variable, None)
                            if first_prefix:
                                decl_prefix = first_prefix[0]
                        # A local const value is not automatically a named constant.
                        constant = k == 9 and (bool(re.search(rb"\bconstexpr\b", decl_prefix)) or
                                               (scope in ("static", "global") and
                                                bool(clang.const_qualified(native))))
                    elif k == 21 or (k == 30 and pk in (2, 3, 4, 5, 31, 32)):
                        # Constructor templates are reported as function templates
                        # rather than CXCursor_Constructor by libclang.
                        if k == 30 and name == clang.string(clang.spelling(parent)):
                            return 2
                        scope = "method"
                    elif k in (8, 30) and pk in (22, 300, 350):
                        scope = "free_function"
                    elif k in (20, 36):
                        scope = "alias"
                    elif k == 22:
                        scope = "namespace"
                    else:
                        return 2
                    rel = path.relative_to(root).as_posix()
                    owner = clang.string(clang.spelling(parent))
                    if (not conforms(name, scope, marker, constant) and
                            (include_exceptions or not reviewed_exception(rel, owner, name, scope))):
                        findings.add((rel, line.value, col.value, name, scope, marker, spelling,
                                      owner, source_line.strip()))
                    return 2
                except Exception as exc:  # Never hide a failed traversal.
                    errors.append(f"visitor failed: {exc}")
                    return 0

            clang.visit(clang.root_cursor(tu), visit, None)
            return findings, errors
        finally:
            clang.dispose_tu(tu)
    finally:
        os.chdir(old_cwd)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compile-commands", type=Path, required=True)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[2])
    parser.add_argument("--libclang", default=os.environ.get("LIBCLANG_PATH") or
                        find_library("clang"))
    parser.add_argument("--resource-dir", type=Path)
    parser.add_argument("--match", action="append", default=[], help="source-file glob (repeatable)")
    parser.add_argument("--fail-on-findings", action="store_true")
    parser.add_argument("--include-exceptions", action="store_true",
                        help="also list narrowly reviewed interoperability exceptions")
    opts = parser.parse_args(argv)
    try:
        if not opts.libclang:
            raise ValueError("libclang not found; supply --libclang /path/to/libclang.so")
        clang = Clang(opts.libclang)
        root = opts.root.resolve()
        commands = json.loads(opts.compile_commands.read_text(encoding="utf-8"))
        if not isinstance(commands, list):
            raise ValueError("compilation database must contain a JSON array")
        records, attempted, failed = set(), set(), 0
        index = clang.create_index(0, 0)
        if not index:
            raise ValueError("libclang failed to create an index")
        try:
            for command in commands:
                source = (Path(command["directory"]) / command["file"]).resolve()
                if not source.is_relative_to(root):
                    continue
                rel = source.relative_to(root).as_posix()
                if opts.match and not any(fnmatch.fnmatchcase(rel, pattern) for pattern in opts.match):
                    continue
                args = compiler_args(command, source, opts.resource_dir)
                key = (source, command["directory"], tuple(args))
                if key in attempted:
                    continue
                attempted.add(key)
                findings, errors = audit(clang, index, root, command, source, args,
                                         opts.include_exceptions)
                records.update(findings)
                if errors:
                    failed += 1
                    for error in errors:
                        print(f"INCOMPLETE {rel}: {error}", file=sys.stderr)
                else:
                    print(f"Audited {rel}", file=sys.stderr)
        finally:
            clang.dispose_index(index)
        writer = csv.writer(sys.stdout, delimiter="\t", lineterminator="\n")
        writer.writerow(["file", "line", "column", "identifier", "scope", "marker",
                         "native_type", "enclosing_declaration", "source"])
        writer.writerows(sorted(records))
        print(f"{len(attempted)} distinct compile commands; {failed} incomplete; "
              f"{len(records)} candidates", file=sys.stderr)
        if not attempted or failed:
            return 2
        return 1 if records and opts.fail_on_findings else 0
    except (OSError, ValueError, KeyError, TypeError, AttributeError) as exc:
        print(f"Identifier audit failed: {exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
