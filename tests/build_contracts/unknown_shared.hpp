#pragma once
#include <lorrs/graph.hpp>
namespace split {
struct Base:lorrs::CObject{virtual int action()=0;LORRS_DECLARE_CLASS(Base,lorrs::CObject);};
struct Holder:lorrs::CObject{std::shared_ptr<Base> target;LORRS_DECLARE_CLASS(Holder,lorrs::CObject);};
}
