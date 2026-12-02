#pragma once

#ifdef _MSC_VER
#include <cstdlib>
#ifdef _DEBUG
#include <crtdbg.h>
#endif
#endif

// Keep assertion and abort failures visible on unattended test runners.
// Do not change the application's CRT settings or disable iterator checks.
inline void configure_noninteractive_test_errors() {
#ifdef _MSC_VER
    _set_error_mode(_OUT_TO_STDERR);
    _set_abort_behavior(0, _CALL_REPORTFAULT);
#ifdef _DEBUG
    const int kinds[] = {_CRT_WARN, _CRT_ERROR, _CRT_ASSERT};
    for (int kind : kinds) {
        _CrtSetReportMode(kind, _CRTDBG_MODE_FILE);
        _CrtSetReportFile(kind, _CRTDBG_FILE_STDERR);
    }
#endif
#endif
}
