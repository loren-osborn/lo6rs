#pragma once
#include <lo6rs/reflection.hpp>
struct CTag {
    int m_code;
};
struct CTagType : lo6rs::CNativeType<CTag> {
    void validate(const void* value) const override {
        if (static_cast<const CTag*>(value)->m_code != 42)
            throw std::invalid_argument("invalid tag");
    }
};
