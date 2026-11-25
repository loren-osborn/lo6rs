#pragma once
#include "custom.hpp"
namespace sample {
struct Parent:lorrs::CObject { Custom value{17}; LORRS_DECLARE_CLASS(Parent,lorrs::CObject); };
struct Child:Parent { int member=9; LORRS_DECLARE_CLASS(Child,Parent); };
struct ArchiveOnly:lorrs::CObject { LORRS_DECLARE_CLASS(ArchiveOnly,lorrs::CObject); };
}
