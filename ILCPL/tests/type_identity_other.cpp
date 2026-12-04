#include "type_identity_shared.hpp"

namespace {
struct Local {};
} // namespace

namespace identity_test {

ilcpl::TypeId other_object() {
    return ilcpl::type_id<Alias>();
}

ilcpl::TypeId other_reference() {
    return ilcpl::type_id<const Object*&>();
}

ilcpl::TypeId other_incomplete() {
    return ilcpl::type_id<Incomplete>();
}

ilcpl::TypeId other_function() {
    return ilcpl::type_id<Function>();
}

ilcpl::TypeId other_private_type() {
    return ilcpl::type_id<Local>();
}

} // namespace identity_test
