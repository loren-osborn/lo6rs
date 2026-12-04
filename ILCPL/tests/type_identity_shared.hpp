#pragma once

#include <ilcpl/type_identity.hpp>

namespace identity_test {

struct Incomplete;
struct Object {};
using Alias = Object;
using Function = int(double);
using Member = int Object::*;

ilcpl::TypeId other_object();
ilcpl::TypeId other_reference();
ilcpl::TypeId other_incomplete();
ilcpl::TypeId other_function();
ilcpl::TypeId other_private_type();

} // namespace identity_test
