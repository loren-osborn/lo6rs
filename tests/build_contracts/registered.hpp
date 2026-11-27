#pragma once
#include "custom.hpp"
namespace sample {
struct Parent : lo6rs::CObject {
    Custom value{17};
    LO6RS_DECLARE_CLASS(Parent, lo6rs::CObject);
};
struct Child : Parent {
    int member = 9;
    LO6RS_DECLARE_CLASS(Child, Parent);
};
struct ArchiveOnly : lo6rs::CObject {
    LO6RS_DECLARE_CLASS(ArchiveOnly, lo6rs::CObject);
};
} // namespace sample
