#pragma once
// Shared record declaration and semantic round-trip assertion.
#include <lo6rs/configured_stream.hpp>
#include <iostream>
#include <sstream>
using namespace lo6rs;
using namespace lo6rs::serialization;
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define THROWS(...)                                                                                \
    do {                                                                                           \
        bool caught = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const CError&) {                                                                   \
            caught = true;                                                                         \
        }                                                                                          \
        CHECK(caught);                                                                             \
    } while (false)
struct CRecord : CObject {
    std::string name = "repeated";
    int number = -123;
    std::vector<std::string> words{"repeated", std::string("a\0b", 3)};
    std::uint64_t wide = UINT64_MAX;
    std::vector<int> samples{12, -34, 56, INT32_MIN, INT32_MAX};
    CRecord* next = nullptr;
    LO6RS_DECLARE_CLASS(CRecord, CObject);
};
inline void check(CRecord& r) {
    CHECK(r.name == "repeated" && r.number == -123 && r.wide == UINT64_MAX);
    CHECK(r.words == (std::vector<std::string>{"repeated", std::string("a\0b", 3)}));
    CHECK(r.samples == (std::vector<int>{12, -34, 56, INT32_MIN, INT32_MAX}));
    CHECK(r.next && r.next->next == &r);
}

void sections();
void primitive_validation();
void boundaries();
void format_cases();
void collection_boundaries();
void empty_auxiliary_sections();
void external_sections();
