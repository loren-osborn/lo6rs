#include "editor_backend_identity.hpp"
#include <lo6rs/config.hpp>

using namespace backend_identity_test;
static_assert(!LO6RS_HAS_RTTI);
#if !defined(_MSC_VER)
static_assert(!LO6RS_HAS_EXCEPTIONS);
#endif
static_assert(TypedBackend<CFirst> && TypedBackend<CSecond>);
static_assert(!TypedBackend<CCommon> && !TypedBackend<CGeneric>);
static_assert(!TypedBackend<CBackend>);

int main() {
    CFirst first(3);
    CSecond second(4);
    CGeneric generic(5);
    CCommon common(6);
    CFirst copy = first;
    CFirst peer = peer_first(7);
    copy = peer;
    if (first.m_value != 3 || second.m_value != 4 || generic.m_value != 5 ||
        common.m_value != 6 || copy.m_value != 7 || peer.m_value != 7)
        return 1;
    if (first.editorType() != ilcpl::type_id<CFirst>() ||
        second.editorType() != ilcpl::type_id<CSecond>() ||
        first.editorType() == second.editorType())
        return 2;
    if (generic.editorType() || common.editorType())
        return 3;
    if (peer_editor_type(first) != ilcpl::type_id<CFirst>() ||
        peer_editor_type(second) != ilcpl::type_id<CSecond>() || peer_editor_type(generic) ||
        peer_editor_type(common) || peer.editorType() != first.editorType() ||
        copy.editorType() != first.editorType())
        return 4;
    return 0;
}
