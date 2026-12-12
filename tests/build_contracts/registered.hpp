#pragma once
#include "custom.hpp"
#include <lo6rs/reflection/macros.hpp>
#include <lo6rs/reflection/scalar_types.hpp>
namespace sample {
struct CParent : lo6rs::CObject {
    CCustom m_value{17};
    LO6RS_DECLARE_CLASS(CParent, lo6rs::CObject);
};
struct CChild : CParent {
    int m_member = 9;
    LO6RS_DECLARE_CLASS(CChild, CParent);
};
struct CArchiveOnly : lo6rs::CObject {
    LO6RS_DECLARE_CLASS(CArchiveOnly, lo6rs::CObject);
};
} // namespace sample
