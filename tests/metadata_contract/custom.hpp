#pragma once
#include <lo6rs/reflection.hpp>
struct CTag {
    int m_code;
};
struct CTagType : lo6rs::CNativeTypeBase<CTag> {
    void validate(const void* value_ptr) const override {
        if (static_cast<const CTag*>(value_ptr)->m_code != 42)
            throw std::invalid_argument("invalid tag");
    }
};
