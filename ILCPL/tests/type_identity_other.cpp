#include "type_identity_shared.hpp"

namespace {
struct CLocal {};
} // namespace

namespace identity_test {

ilcpl::CTypeId other_object() {
    return ilcpl::type_id<Alias>();
}

ilcpl::CTypeId other_reference() {
    return ilcpl::type_id<const CObject*&>();
}

ilcpl::CTypeId other_incomplete() {
    return ilcpl::type_id<CIncomplete>();
}

ilcpl::CTypeId other_function() {
    return ilcpl::type_id<Function>();
}

ilcpl::CTypeId other_private_type() {
    return ilcpl::type_id<CLocal>();
}

} // namespace identity_test
