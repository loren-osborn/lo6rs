#pragma once
// Custom graph-format declarations are selected by the target-wide format inventory.
#include <lo6rs/lo6rs.hpp>
#include <span>
#include <iostream>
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
struct CSectionNode : CObject {
    static inline int live = 0;
    std::uint8_t value = 0;
    std::uint8_t width = 1;
    std::shared_ptr<CSectionNode> next;
    CSectionNode* alias = nullptr;
    explicit CSectionNode(std::uint8_t w = 1) : width(w) {
        ++live;
    }
    ~CSectionNode() override {
        --live;
    }
    LO6RS_DECLARE_CLASS(CSectionNode, CObject);
};

void parameterized_test();
void dictionary_test();
void sectioned_test();
