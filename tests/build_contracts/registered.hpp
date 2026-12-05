#pragma once
#include "custom.hpp"
namespace sample {
struct CParent : lo6rs::CObject {
    CCustom value{17};
    LO6RS_DECLARE_CLASS(CParent, lo6rs::CObject);
};
struct CChild : CParent {
    int member = 9;
    LO6RS_DECLARE_CLASS(CChild, CParent);
};
struct CArchiveOnly : lo6rs::CObject {
    LO6RS_DECLARE_CLASS(CArchiveOnly, lo6rs::CObject);
};
} // namespace sample
