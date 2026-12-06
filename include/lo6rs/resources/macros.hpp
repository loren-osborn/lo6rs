/** @file
 * @brief Native and reflected owner-aware resource assignment macros.
 */
#pragma once
#include <lo6rs/resources/index_type.hpp>
#include <lo6rs/reflection/property.hpp>

// The same typed assignment machinery serves native and reflected writes.
// OPTIONAL is an internal dispatch choice: explicit callbacks must exist;
// the historical token-pasted callback is optional.
#define LO6RS_DETAIL_RESOURCE_SET_HOOK(OWNER, MEMBER, VALUE, CALLBACK, OPTIONAL)                   \
    ((OWNER)->MEMBER.trySet((VALUE), [owner_ptr = (OWNER)]<class R>(                               \
                                         const R& ref, std::int32_t old, std::int32_t next) {      \
        [&]<class Owner>(Owner* target_ptr) {                                                      \
            if constexpr (OPTIONAL) {                                                              \
                if constexpr (requires { target_ptr->CALLBACK(ref, old, next); })                  \
                    target_ptr->CALLBACK(ref, old, next);                                          \
            } else {                                                                               \
                target_ptr->CALLBACK(ref, old, next);                                              \
            }                                                                                      \
        }(owner_ptr);                                                                              \
    }))
#define LO6RS_DETAIL_RESOURCE_SET(OWNER, MEMBER, VALUE)                                            \
    LO6RS_DETAIL_RESOURCE_SET_HOOK(OWNER, MEMBER, VALUE, on_##MEMBER##_changing, true)
/// Try changing MEMBER using its optional owner callback; returns SetResourceResult.
#define LO6RS_TRY_SET_RESOURCE(MEMBER, VALUE) LO6RS_DETAIL_RESOURCE_SET(this, MEMBER, VALUE)
/// Change MEMBER through the same callback, throwing on failure.
#define LO6RS_SET_RESOURCE(MEMBER, VALUE)                                                          \
    (::lo6rs::resources::require_resource_change(LO6RS_TRY_SET_RESOURCE(MEMBER, VALUE)))

/// Try a change with an explicitly named native callback; a missing or
/// incompatible callback is a compile-time error, not a silent opt-out.
#define LO6RS_TRY_SET_RESOURCE_WITH_CALLBACK(MEMBER, VALUE, CALLBACK)                              \
    LO6RS_DETAIL_RESOURCE_SET_HOOK(this, MEMBER, VALUE, CALLBACK, false)
/// Use the explicit callback and throw on unsuccessful resource assignment.
#define LO6RS_SET_RESOURCE_WITH_CALLBACK(MEMBER, VALUE, CALLBACK)                                  \
    (::lo6rs::resources::require_resource_change(                                                  \
        LO6RS_TRY_SET_RESOURCE_WITH_CALLBACK(MEMBER, VALUE, CALLBACK)))

/// Register a managed member with an explicit persistent name and callback.
#define LO6RS_PRESENTED_RESOURCE_PROPERTY_NAMED_WITH_CALLBACK(MEMBER, PROGRAMMATIC, HUMAN,         \
                                                              PRESENTATION, CALLBACK)              \
    builder_ptr->addManagedProperty(                                                               \
        ::lo6rs::CName{PROGRAMMATIC, HUMAN}, &Lo6rsSelf::MEMBER,                                   \
        ::lo6rs::resources::resource_index_type<decltype(Lo6rsSelf::MEMBER)>(),                    \
        [](Lo6rsSelf& owner, const auto& next) {                                                   \
            ::lo6rs::resources::require_resource_change(                                           \
                LO6RS_DETAIL_RESOURCE_SET_HOOK(&owner, MEMBER, next, CALLBACK, false));            \
        },                                                                                         \
        (PRESENTATION))
#define LO6RS_RESOURCE_PROPERTY_NAMED_WITH_CALLBACK(MEMBER, PROGRAMMATIC, HUMAN, CALLBACK)         \
    LO6RS_PRESENTED_RESOURCE_PROPERTY_NAMED_WITH_CALLBACK(                                         \
        MEMBER, PROGRAMMATIC, HUMAN, ::lo6rs::PropertyPresentation::NORMAL, CALLBACK)

/// Register a managed member with a wire name independent of its C++ identifier.
#define LO6RS_PRESENTED_RESOURCE_PROPERTY_NAMED(MEMBER, PROGRAMMATIC, HUMAN, PRESENTATION)         \
    builder_ptr->addManagedProperty(                                                               \
        ::lo6rs::CName{PROGRAMMATIC, HUMAN}, &Lo6rsSelf::MEMBER,                                   \
        ::lo6rs::resources::resource_index_type<decltype(Lo6rsSelf::MEMBER)>(),                    \
        [](Lo6rsSelf& owner, const auto& next) {                                                   \
            ::lo6rs::resources::require_resource_change(                                           \
                LO6RS_DETAIL_RESOURCE_SET(&owner, MEMBER, next));                                  \
        },                                                                                         \
        (PRESENTATION))
/// Register a managed reflected member that uses the native setter contract.
#define LO6RS_PRESENTED_RESOURCE_PROPERTY(MEMBER, HUMAN, PRESENTATION)                             \
    LO6RS_PRESENTED_RESOURCE_PROPERTY_NAMED(MEMBER, #MEMBER, HUMAN, PRESENTATION)
/// Register an ordinary editable retaining resource member with an explicit name.
#define LO6RS_RESOURCE_PROPERTY_NAMED(MEMBER, PROGRAMMATIC, HUMAN)                                 \
    LO6RS_PRESENTED_RESOURCE_PROPERTY_NAMED(MEMBER, PROGRAMMATIC, HUMAN,                           \
                                            ::lo6rs::PropertyPresentation::NORMAL)
/// Register an ordinary editable retaining resource member.
#define LO6RS_RESOURCE_PROPERTY(MEMBER, HUMAN) LO6RS_RESOURCE_PROPERTY_NAMED(MEMBER, #MEMBER, HUMAN)
