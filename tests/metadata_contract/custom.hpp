#pragma once
#include <lo6rs/reflection.hpp>
struct Tag {
    int code;
};
struct TagType : lo6rs::CNativeType<Tag> {
    void validate(const void* value) const override {
        if (static_cast<const Tag*>(value)->code != 42)
            throw std::invalid_argument("invalid tag");
    }
};
