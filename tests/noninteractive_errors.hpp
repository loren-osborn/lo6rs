#pragma once

#ifdef _MSC_VER
#include <cstdlib>
#ifdef _DEBUG
#include <cstdio>
#include <crtdbg.h>
#include <exception>
#include <new>
#endif
#endif

// Keep assertion and abort failures visible on unattended test runners.
// Do not change the application's CRT settings or disable iterator checks.
inline void configure_noninteractive_test_errors() {
#ifdef _MSC_VER
    _set_error_mode(_OUT_TO_STDERR);
    _set_abort_behavior(0, _CALL_REPORTFAULT);
#ifdef _DEBUG
    // Distinguish termination during C++ exception handling from CRT aborts.
    // This handler is test-only and still terminates the process.
    std::set_terminate([] {
        if (auto error = std::current_exception()) {
            try {
                std::rethrow_exception(error);
            } catch (const std::bad_alloc&) {
                std::fputs("test terminate: active std::bad_alloc\n", stderr);
            } catch (const std::exception& e) {
                std::fprintf(stderr, "test terminate: active exception: %s\n", e.what());
            } catch (...) {
                std::fputs("test terminate: active non-standard exception\n", stderr);
            }
        } else {
            std::fputs("test terminate: no active exception\n", stderr);
        }
        std::fflush(stderr);
        std::abort();
    });
    const int kinds[] = {_CRT_WARN, _CRT_ERROR, _CRT_ASSERT};
    for (int kind : kinds) {
        _CrtSetReportMode(kind, _CRTDBG_MODE_FILE);
        _CrtSetReportFile(kind, _CRTDBG_FILE_STDERR);
    }
#endif
#endif
}
