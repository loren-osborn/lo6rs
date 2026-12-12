/** @file
 * @brief Compiler capabilities and opt-in native cast verification.
 */
#pragma once

#if defined(__cpp_rtti) || defined(_CPPRTTI) || defined(__GXX_RTTI)
#define LO6RS_HAS_RTTI 1
#else
#define LO6RS_HAS_RTTI 0
#endif

#if defined(__cpp_exceptions) || defined(_CPPUNWIND) || defined(__EXCEPTIONS)
#define LO6RS_HAS_EXCEPTIONS 1
#else
#define LO6RS_HAS_EXCEPTIONS 0
#endif

#ifndef LO6RS_ENABLE_EXCEPTIONS
#define LO6RS_ENABLE_EXCEPTIONS 0
#endif
#if LO6RS_ENABLE_EXCEPTIONS && !LO6RS_HAS_EXCEPTIONS
#error "LO6RS_ENABLE_EXCEPTIONS requires compiler exception support"
#endif

// Program-wide opt-in; do not change this between TUs sharing LO6RS headers.
#ifndef LO6RS_VERIFY_NATIVE_CASTS
#define LO6RS_VERIFY_NATIVE_CASTS 0
#endif
#if LO6RS_VERIFY_NATIVE_CASTS && !LO6RS_HAS_RTTI
#error "LO6RS_VERIFY_NATIVE_CASTS requires compiler RTTI"
#endif
