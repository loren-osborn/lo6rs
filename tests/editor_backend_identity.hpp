#pragma once
#include <lo6rs/editor/backend.hpp>

namespace backend_identity_test {
using namespace lo6rs::editor;

struct CCommon : CBackend {
    int m_value;
    explicit CCommon(int value) : m_value(value) {}
    void present(CSession&) override {}
};
struct CFirst final : CTypedBackend<CFirst, CCommon> {
    explicit CFirst(int value) : CTypedBackend(value) {}
};
struct CSecond final : CTypedBackend<CSecond, CCommon> {
    explicit CSecond(int value) : CTypedBackend(value) {}
};
struct CGeneric final : CCommon {
    using CCommon::CCommon;
};
std::optional<ilcpl::CTypeId> peer_editor_type(const CBackend& backend) noexcept;
CFirst peer_first(int value);
} // namespace backend_identity_test
