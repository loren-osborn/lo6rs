#pragma once
// Custom graph-format declarations are selected by the target-wide format inventory.
#include <lo6rs/lo6rs.hpp>
#include <span>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::serialization;
#define LO6RS_TEST_CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define LO6RS_TEST_THROWS(...)                                                                                \
    do {                                                                                           \
        bool caught_bool = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const CError&) {                                                                   \
            caught_bool = true;                                                                         \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                                             \
    } while (false)
struct CSectionNode : CObject {
    static inline int sm_live = 0;
    std::uint8_t m_value = 0;
    std::uint8_t m_width = 1;
    std::shared_ptr<CSectionNode> m_pNext;
    CSectionNode* m_pAlias = nullptr;
    explicit CSectionNode(std::uint8_t w = 1) : m_width(w) {
        ++sm_live;
    }
    ~CSectionNode() override {
        --sm_live;
    }
    LO6RS_DECLARE_CLASS(CSectionNode, CObject);
};

void parameterized_test();
void dictionary_test();
void sectioned_test();
