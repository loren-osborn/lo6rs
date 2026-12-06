#pragma once
// Shared record declaration and semantic round-trip assertion.
#include <lo6rs/configured_stream.hpp>
#include <iostream>
#include <sstream>
using namespace lo6rs;
using namespace lo6rs::serialization;
#define LO6RS_TEST_CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define LO6RS_TEST_THROWS(...)                                                                                \
    do {                                                                                           \
        bool caught_bool = false;                                                                  \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const CError&) {                                                                   \
            caught_bool = true;                                                                    \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                                        \
    } while (false)
struct CRecord : CObject {
    std::string m_name = "repeated";
    int m_number = -123;
    std::vector<std::string> m_words{"repeated", std::string("a\0b", 3)};
    std::uint64_t m_wide = UINT64_MAX;
    std::vector<int> m_samples{12, -34, 56, INT32_MIN, INT32_MAX};
    CRecord* m_pNext = nullptr;
    LO6RS_DECLARE_CLASS(CRecord, CObject);
};
inline void check(CRecord& r) {
    LO6RS_TEST_CHECK(r.m_name == "repeated" && r.m_number == -123 && r.m_wide == UINT64_MAX);
    LO6RS_TEST_CHECK(r.m_words == (std::vector<std::string>{"repeated", std::string("a\0b", 3)}));
    LO6RS_TEST_CHECK(r.m_samples == (std::vector<int>{12, -34, 56, INT32_MIN, INT32_MAX}));
    LO6RS_TEST_CHECK(r.m_pNext && r.m_pNext->m_pNext == &r);
}

void sections();
void primitive_validation();
void boundaries();
void format_cases();
void collection_boundaries();
void empty_auxiliary_sections();
void external_sections();
