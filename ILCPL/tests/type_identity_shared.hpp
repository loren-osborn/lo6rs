#pragma once

#include <ilcpl/type_identity.hpp>

namespace identity_test {

struct CIncomplete;
struct CObject {};
using Alias = CObject;
using Function = int(double);
using Member = int CObject::*;

ilcpl::CTypeId other_object();
ilcpl::CTypeId other_reference();
ilcpl::CTypeId other_incomplete();
ilcpl::CTypeId other_function();
ilcpl::CTypeId other_private_type();

} // namespace identity_test
