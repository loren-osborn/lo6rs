# IDE and editor setup

LO6RS has one authoritative CMake project. Use CMake 3.20+ (a current release
is recommended), a C++20 compiler, the selected generator's build tools, and
optional SDKs from [build.md](build.md). The checked-in presets use schema 2;
there are no platform conditions. Select a preset for your installed toolchain,
not just the first item in the list. The VS 2022 generator itself needs CMake
3.21+, but the project and the preset schema still support 3.20.

## Native CMake workflow

From the repository root, use `cmake --list-presets`, `cmake --preset NAME`,
`cmake --build --preset NAME --parallel 2`, `ctest --preset NAME`. Single-config
presets encode the build type; for VS, Xcode and Ninja Multi-Config append
`-debug` or `-release` to the **build/test** preset, not the configure preset.
The directory is `build/<configure-preset>`. IDEs should open the same source
root and keep distinct binary directories per toolchain and compiler mode.
Use `err_as_val_only-rtti` for general development while the core is being migrated;
`err_as_val_only-nortti` tests native RTTI independence, `noexcept-nortti` exposes
remaining actual compiler-exception blockers, and `exceptions-rtti` enables
optional source-site propagation. These are different from IDE debugger modes.
Build the `lo6rs_development_features` and `lo6rs_compiler_features_*` targets
for a quick compiler capability check and `lo6rs_development_core_probe` for
an explicit full-header compilation gate. A full disabled build is not yet
expected to pass; do not exclude the failing core targets to make it appear green.

## Native integrations (documented, not interactively qualified)

| Environment | Recommended workflow |
|---|---|
| Visual Studio | Open the repository with **File > Open > Folder** and use CMake Presets to select a `ninja-msvc-*`, `ninja-clangcl-*`, or `vs2022-msvc-x64-*` configuration, with the appropriate installed compiler environment. Alternatively configure `vs2022-msvc-x64-err_as_val_only-rtti`, then open the generated `lo6rs.sln` in that build tree. For VS 2019 use `vs-msvc-x64-*`. Select Debug/Release in the IDE; build and debug individual test executable targets. |
| VS Code | Install Microsoft's C/C++ and CMake Tools (or clangd for code analysis). Open the folder; use CMake: Select Configure Preset, Select Build Preset, Select Test Preset, Build, Run Tests and Debug. Select the test executable as the launch/debug target. Do not duplicate CMake flags in `c_cpp_properties.json`. |
| Xcode | Install Xcode and command-line tools, configure `xcode-appleclang-err_as_val_only-rtti`, open `build/xcode-appleclang-err_as_val_only-rtti/lo6rs.xcodeproj`. Choose a target/scheme and Debug or Release. Use the matching CTest preset for suites; no handwritten Xcode project. |
| Qt Creator | Open `CMakeLists.txt`, import CMake presets when prompted or import an existing build, select a kit with matching compiler, debugger and CMake generator. Qt itself is not required; leave `LO6RS_WITH_QT` off unless developing the Qt adapter. |
| CLion | Open the CMake source root. Enable/import the preset-based CMake profiles, associate each with the correct local toolchain/environment and use its imported binary directory. Select a profile and run/debug a test target or CTest. Do not reuse a default profile directory for multiple modes. |
| KDevelop | Open/import the existing `CMakeLists.txt` as a CMake project; select the matching compiler, generator and existing binary directory (or a new distinct directory); use the project's CMake build and launch targets. A separate KDevelop project generator is not required. |
| Eclipse CDT | Use the modern Core Build System CMake project workflow for existing sources (menu names vary by version); point to the repository, select a toolchain and CMake build directory. If the UI cannot import presets, configure externally and use a separate directory for each launch/build configuration. The CDT LSP integration can also consume a compilation database. |
| CMake GUI | Set source to the repository and binary directory to a unique `build/<profile>`. Choose compiler/generator/platform in Configure, set all three mode variables, Generate, then build/test that tree in CMake or the generated IDE. |

For Windows Ninja presets initialize the desired Visual Studio Developer
PowerShell/Command Prompt (matching target architecture and SDK) before
running CMake. `clang-cl` also needs the MSVC-compatible SDK/STL environment.
The default MSVC-compatible Any backend requires Boost headers; use a local
preset with a vcpkg toolchain or `Boost_DIR`, as described in build.md. VS
native generators discover the installed MSVC toolset. Xcode and AppleClang
Ninja use the default native architecture unless a local preset specifies
`CMAKE_OSX_ARCHITECTURES` (`arm64`, `x86_64`, or `arm64;x86_64`). Keep these
variants, Windows ARM64/x86, cross-compiled toolchains and SDKs in uniquely
named build directories.

## Other editors and optional legacy generators

Ninja and Makefiles export `compile_commands.json` in the selected build tree.
For clangd, use `clangd --compile-commands-dir=build/ninja-clang-debug-err_as_val_only-rtti`
or configure the equivalent local editor setting. Vim/Neovim, Emacs, Kate,
Sublime Text, CodeLite and other editors can use clangd/compilation databases
plus external CMake build/test commands. Select a single-config build for an
unambiguous database; a multi-config Ninja database may contain multiple
commands per source. Visual Studio/Xcode do not reliably export this database;
use their native code models or a separate matching Ninja tree. Do not copy a
stale database to the repository root or commit a global one.

Code::Blocks can use external CMake builds (configure using a preset, build
and run CTest in its terminal/external tools, use the source tree for editing
and the selected test executable for debugging). Where `cmake --help` lists
legacy generators, these optional alternatives generate additional IDE files:

```sh
cmake -S . -B build/codeblocks-gcc-debug -G "CodeBlocks - Ninja" -DCMAKE_CXX_COMPILER=g++ -DCMAKE_BUILD_TYPE=Debug -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DLO6RS_COMPILER_EXCEPTIONS=ON -DLO6RS_NATIVE_EXCEPTION_PROPAGATION=OFF -DLO6RS_COMPILER_RTTI=ON
cmake -S . -B build/eclipse-gcc-debug -G "Eclipse CDT4 - Unix Makefiles" -DCMAKE_CXX_COMPILER=g++ -DCMAKE_BUILD_TYPE=Debug -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DLO6RS_COMPILER_EXCEPTIONS=ON -DLO6RS_NATIVE_EXCEPTION_PROPAGATION=OFF -DLO6RS_COMPILER_RTTI=ON
```

Open the generated `.cbp` or Eclipse project, keeping its generated files in
that binary tree. Analogous CodeLite/Kate/Sublime supplementary generators
are optional when available. CMake deprecated extra generators in 3.27; no
LO6RS target depends on them. If unavailable, use the external build workflow
above or native File API integration. Generated projects and machine-local
settings should remain untracked; do not add parallel build definitions.

Official references: [CMake presets 3.20](https://cmake.org/cmake/help/v3.20/manual/cmake-presets.7.html),
[CMake IDE integration](https://cmake.org/cmake/help/latest/guide/ide-integration/),
[CMake generators](https://cmake.org/cmake/help/latest/manual/cmake-generators.7.html),
[Qt Creator presets](https://doc.qt.io/qtcreator/creator-build-settings-cmake-presets.html),
[CLion presets](https://www.jetbrains.com/help/clion/cmake-presets.html),
[Eclipse Core Build](https://help.eclipse.org/latest/topic/org.eclipse.cdt.doc.user/getting_started/core_build_system.htm),
[VS Code CMake Tools](https://code.visualstudio.com/docs/cpp/cmake-linux).
