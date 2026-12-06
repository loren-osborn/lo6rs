/** @file
 * @brief Native invocation transport metadata, independent of configured formats.
 */
#pragma once
#include <lo6rs/reflection/type.hpp>
#include <ilcpl/type_catalog.hpp>

namespace lo6rs {
/// Native method calling convention, separate from semantic value type.
enum class Passing { VALUE, MUTABLE_REFERENCE, CONST_REFERENCE };

struct CObjectRef {
    const CObject* m_pObject{};
    bool m_bReadOnly{};
};
/// Optional transport metadata for an invocation-only type. No serialization
/// descriptor is constructed or registered for it.
struct CNativeCallValue {
    const ilcpl::CNativeType* m_pStorage;
    ClassAccessor m_pObjectClass{};
    bool m_bObjectPointer{};
    bool m_bObjectConst{};
    memory::any (*m_pCopyBoxed)(const memory::any&){};
    memory::any (*m_pBoxObject)(CObjectRef){};
    memory::any (*m_pCopyReference)(const memory::any&){};
    const CObject* (*m_pObjectResult)(const memory::any&){};
};
} // namespace lo6rs
