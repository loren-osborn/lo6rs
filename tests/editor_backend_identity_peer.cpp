#include "editor_backend_identity.hpp"

namespace backend_identity_test {
std::optional<ilcpl::CTypeId> peer_editor_type(const CBackend& backend) noexcept {
    return backend.editorType();
}
CFirst peer_first(int value) {
    return CFirst(value);
}
} // namespace backend_identity_test
