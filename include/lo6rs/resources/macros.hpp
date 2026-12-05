/** @file
 * @brief Native and reflected owner-aware resource assignment macros.
 */
#pragma once
#include <lo6rs/resources/index_type.hpp>
#include <lo6rs/reflection/property.hpp>

// The same typed assignment machinery serves native and reflected writes.
#define LO6RS_DETAIL_RESOURCE_SET(OWNER, MEMBER, VALUE)                                            \
    ((OWNER)->MEMBER.try_set((VALUE), [lo6rs_owner = (OWNER)]<class R>(                            \
                                          const R& ref, std::int32_t old, std::int32_t next) {     \
        [&]<class Owner>(Owner* owner_ptr) {                                                           \
            if constexpr (requires { owner_ptr->on_##MEMBER##_changing(ref, old, next); })             \
                owner_ptr->on_##MEMBER##_changing(ref, old, next);                                     \
        }(lo6rs_owner);                                                                            \
    }))
/// Try changing MEMBER using its optional owner callback; returns SetResourceResult.
#define LO6RS_TRY_SET_RESOURCE(MEMBER, VALUE) LO6RS_DETAIL_RESOURCE_SET(this, MEMBER, VALUE)
/// Change MEMBER through the same callback, throwing on failure.
#define LO6RS_SET_RESOURCE(MEMBER, VALUE)                                                          \
    (::lo6rs::resources::require_resource_change(LO6RS_TRY_SET_RESOURCE(MEMBER, VALUE)))

/// Register a managed member with a wire name independent of its C++ identifier.
#define LO6RS_PRESENTED_RESOURCE_PROPERTY_NAMED(MEMBER, PROGRAMMATIC, HUMAN, PRESENTATION) \
    builder_ptr->addManagedProperty( \
        ::lo6rs::CName{PROGRAMMATIC, HUMAN}, &Lo6rsSelf::MEMBER, \
        ::lo6rs::resources::resource_index_type<decltype(Lo6rsSelf::MEMBER)>(), \
        [](Lo6rsSelf& owner, const auto& next) { \
            ::lo6rs::resources::require_resource_change( \
                LO6RS_DETAIL_RESOURCE_SET(&owner, MEMBER, next)); \
        }, \
        (PRESENTATION))
/// Register a managed reflected member that uses the native setter contract.
#define LO6RS_PRESENTED_RESOURCE_PROPERTY(MEMBER, HUMAN, PRESENTATION) \
    LO6RS_PRESENTED_RESOURCE_PROPERTY_NAMED(MEMBER, #MEMBER, HUMAN, PRESENTATION)
/// Register an ordinary editable retaining resource member with an explicit name.
#define LO6RS_RESOURCE_PROPERTY_NAMED(MEMBER, PROGRAMMATIC, HUMAN) \
    LO6RS_PRESENTED_RESOURCE_PROPERTY_NAMED(MEMBER, PROGRAMMATIC, HUMAN, ::lo6rs::PropertyPresentation::NORMAL)
/// Register an ordinary editable retaining resource member.
#define LO6RS_RESOURCE_PROPERTY(MEMBER, HUMAN) \
    LO6RS_RESOURCE_PROPERTY_NAMED(MEMBER, #MEMBER, HUMAN)
