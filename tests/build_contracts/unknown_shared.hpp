#pragma once
#include <lo6rs/graph.hpp>
namespace split {
struct Base : lo6rs::CObject {
    virtual int action() = 0;
    LO6RS_DECLARE_CLASS(Base, lo6rs::CObject);
};
struct Holder : lo6rs::CObject {
    std::shared_ptr<Base> target;
    LO6RS_DECLARE_CLASS(Holder, lo6rs::CObject);
};
} // namespace split
