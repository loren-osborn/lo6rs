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
        [&]<class Owner>(Owner* owner) {                                                           \
            if constexpr (requires { owner->on_##MEMBER##_changing(ref, old, next); })             \
                owner->on_##MEMBER##_changing(ref, old, next);                                     \
        }(lo6rs_owner);                                                                            \
    }))
/// Try changing MEMBER using its optional owner callback; returns SetResourceResult.
#define LO6RS_TRY_SET_RESOURCE(MEMBER, VALUE) LO6RS_DETAIL_RESOURCE_SET(this, MEMBER, VALUE)
/// Change MEMBER through the same callback, throwing on failure.
#define LO6RS_SET_RESOURCE(MEMBER, VALUE)                                                          \
    (::lo6rs::resources::require_resource_change(LO6RS_TRY_SET_RESOURCE(MEMBER, VALUE)))

/// Register a managed reflected member that uses the native setter contract.
#define LO6RS_PRESENTED_RESOURCE_PROPERTY(MEMBER, HUMAN, PRESENTATION)                             \
    builder->add_managed_property(                                                                 \
        ::lo6rs::Name{#MEMBER, HUMAN}, &lo6rs_self::MEMBER,                                        \
        ::lo6rs::resources::resource_index_type<decltype(lo6rs_self::MEMBER)>(),                   \
        [](lo6rs_self& owner, const auto& next) {                                                  \
            ::lo6rs::resources::require_resource_change(                                           \
                LO6RS_DETAIL_RESOURCE_SET(&owner, MEMBER, next));                                  \
        },                                                                                         \
        (PRESENTATION))
/// Register an ordinary editable retaining resource member.
#define LO6RS_RESOURCE_PROPERTY(MEMBER, HUMAN)                                                     \
    LO6RS_PRESENTED_RESOURCE_PROPERTY(MEMBER, HUMAN, ::lo6rs::PropertyPresentation::normal)
