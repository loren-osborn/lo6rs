"""On failed Windows CTest runs, diagnose selected lifetime and Debug contracts.

Keep the original CI failure authoritative. Re-execute the failed binaries to
record full Windows exit codes, then build only those targets with MSVC ASan.
No SDKs or developer packages are installed by this diagnostic.
"""
import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import xml.etree.ElementTree as ET

RUNTIME_TESTS = ("lo6rs_runtime_dispatch_tests", "lo6rs_runtime_values_tests")
NATIVE_PROBE = "lo6rs_runtime_native_probe"


DEBUG_TESTS = {
    "lo6rs_alife_cooperative_acceptance": ("lo6rs_alife", "cooperative-self-test"),
    "memory.catalog_failure": ("lo6rs_memory_failure_sweeps", "catalog_failure"),
    "memory.editor_failure": ("lo6rs_memory_failure_sweeps", "editor_failure"),
    "memory.owned_value_failure": ("lo6rs_owned_value_failure",),
    "memory.editor_publication_failure": ("lo6rs_editor_publication_failure",),
}


def failed_test_names(junit):
    root = ET.parse(junit).getroot()
    return {case.get("name") for case in root.iter("testcase")
            if case.find("failure") is not None or case.find("error") is not None}


def failed_debug_tests(junit):
    failed = failed_test_names(junit)
    return [name for name in DEBUG_TESTS if name in failed]


def find_debugger():
    """Use only a debugger already installed on the runner."""
    found = shutil.which("cdb.exe")
    if found:
        return Path(found)
    program_files = os.environ.get("ProgramFiles(x86)")
    if program_files:
        candidate = Path(program_files) / "Windows Kits" / "10" / "Debuggers" / "x64" / "cdb.exe"
        if candidate.is_file():
            return candidate
    return None


def failed_runtime_tests(junit):
    failed = failed_test_names(junit)
    if NATIVE_PROBE in failed:
        failed.add(RUNTIME_TESTS[1])
    return [name for name in RUNTIME_TESTS if name in failed]


def windows_status(code):
    return f"{code} (0x{code & 0xffffffff:08x})"


def generator_arguments(primary_build):
    """Reuse the primary build's Visual Studio selection without copying its flags."""
    settings = {}
    for line in (primary_build / "CMakeCache.txt").read_text(encoding="utf-8").splitlines():
        match = re.fullmatch(r"(CMAKE_GENERATOR(?:_PLATFORM|_TOOLSET|_INSTANCE)?):[^=]+=(.*)", line)
        if match:
            settings[match.group(1)] = match.group(2)
    generator = settings.get("CMAKE_GENERATOR", "")
    if not generator.startswith("Visual Studio "):
        raise RuntimeError("Primary build must use a Visual Studio generator")
    args = ["-G", generator]
    for key, option in (("CMAKE_GENERATOR_PLATFORM", "-A"),
                        ("CMAKE_GENERATOR_TOOLSET", "-T")):
        if settings.get(key):
            args.extend((option, settings[key]))
    if settings.get("CMAKE_GENERATOR_INSTANCE"):
        args.append("-DCMAKE_GENERATOR_INSTANCE=" + settings["CMAKE_GENERATOR_INSTANCE"])
    return args


def asan_configure(source, build, primary_build):
    # Debug's default /RTC1 and incremental linking are incompatible with ASan.
    # Preserve the chosen configuration's optimization level and CRT selection.
    # Replacing CMAKE_CXX_FLAGS also replaces CMake's MSVC defaults; keep
    # exception unwinding, RTTI and the ordinary Windows preprocessor macros.
    return ["cmake", "-S", str(source), "-B", str(build), *generator_arguments(primary_build),
            "-DBUILD_TESTING=ON", "-DLO6RS_BUILD_TESTS=ON",
            "-DLO6RS_BUILD_EXAMPLES=OFF", "-DLO6RS_BUILD_BENCHMARKS=OFF",
            "-DLO6RS_INSTALL=ON", "-DLO6RS_REQUIRE_SCRIPT_ENGINES=ON",
            *[f"-DLO6RS_WITH_{sdk}=OFF" for sdk in
              ("DUKTAPE", "NODE", "LUA", "PHYSFS", "NCURSES", "QT", "IMGUI")],
            "-DCMAKE_CXX_FLAGS=/DWIN32 /D_WINDOWS /GR /EHsc /bigobj /Zc:preprocessor /Zc:__cplusplus /fsanitize=address /Zi",
            "-DCMAKE_CXX_FLAGS_DEBUG=/Od /Ob0 /Zi",
            "-DCMAKE_EXE_LINKER_FLAGS_DEBUG=/DEBUG /INCREMENTAL:NO",
            "-DCMAKE_EXE_LINKER_FLAGS_RELEASE=/DEBUG /INCREMENTAL:NO"]


def compiler_directory(build):
    for path in sorted((build / "CMakeFiles").glob("*/CMakeCXXCompiler.cmake")):
        match = re.search(r'set\(CMAKE_CXX_COMPILER "([^"]+)"\)',
                          path.read_text(encoding="utf-8"))
        if match:
            return Path(match.group(1)).parent
    raise RuntimeError("Could not locate the compiler selected by CMake")


def diagnose(source, build, config, log):
    def emit(line):
        print(line, flush=True)
        print(line, file=log, flush=True)

    def run(command, env=None, timeout=None, cwd=source):
        emit(f"\nCommand: {subprocess.list2cmdline([str(arg) for arg in command])}")
        with subprocess.Popen(command, cwd=cwd, env=env, stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, text=True, errors="replace") as process:
            if timeout is None:
                for line in process.stdout:
                    emit(line.rstrip("\n"))
                code = process.wait()
            else:
                try:
                    output, _ = process.communicate(timeout=timeout)
                except subprocess.TimeoutExpired:
                    process.kill()
                    output, _ = process.communicate()
                    for line in output.splitlines():
                        emit(line)
                    emit(f"Diagnostic executable timed out after {timeout} seconds")
                    return 1
                for line in output.splitlines():
                    emit(line)
                code = process.returncode
        emit(f"Exit status: {windows_status(code)}")
        return code

    try:
        junit = build / "ctest.xml"
        tests = failed_runtime_tests(junit)
        debug_tests = failed_debug_tests(junit)
        debug_failed = False
        if debug_tests:
            debugger = find_debugger()
            if debugger is None:
                emit("Windows debugger not found; recording native exit statuses only.")
            for name in debug_tests:
                target, *arguments = DEBUG_TESTS[name]
                command = [str(build / config / f"{target}.exe"), *arguments]
                emit(f"\nFailed CTest contract: {name}")
                code = run(command, timeout=60, cwd=build)
                debug_failed |= bool(code)
                if code and debugger is not None:
                    # Break at the CRT abort path or an unhandled native exception,
                    # then print the event and stack. The direct exit code above
                    # remains authoritative even if the debugger itself exits zero.
                    run([str(debugger), "-c",
                         "bu ucrtbased!abort; bu ucrtbase!abort; g; .lastevent; kv; q",
                         *command], timeout=90, cwd=build)
        if not tests:
            if not debug_tests:
                emit("No selected CTest contract failed; no targeted diagnostic needed.")
            return int(debug_failed)
        def run_contracts(directory, env=None):
            failed = False
            for name in tests:
                command = [str(directory / config / f"{name}.exe")]
                if name == RUNTIME_TESTS[1]:
                    # A separate process isolates the native compiler/STL paths.
                    failed |= bool(run([*command, "--native-probe"], env, timeout=60))
                failed |= bool(run(command, env, timeout=60))
            return failed

        run_contracts(build)
        instrumented = build.with_name(build.name + "-asan")
        if run(asan_configure(source, instrumented, build)):
            return 1
        if run(["cmake", "--build", str(instrumented), "--config", config,
                "--parallel", "2", "--target", *tests]):
            return 1
        env = dict(os.environ)
        compiler = compiler_directory(instrumented)
        env["PATH"] = str(compiler) + os.pathsep + env.get("PATH", "")
        env["ASAN_OPTIONS"] = "halt_on_error=1"
        return int(run_contracts(instrumented, env) or debug_failed)
    except (OSError, ET.ParseError, RuntimeError) as error:
        emit(f"Diagnostic could not complete: {error}")
        return 1


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", type=Path, required=True)
    parser.add_argument("--config", choices=("Debug", "Release"), required=True)
    args = parser.parse_args()
    source = Path(__file__).resolve().parents[2]
    build = args.build_dir.resolve()
    with (build / "msvc-runtime-diagnostics.log").open("w", encoding="utf-8") as log:
        return diagnose(source, build, args.config, log)


if __name__ == "__main__":
    sys.exit(main())
