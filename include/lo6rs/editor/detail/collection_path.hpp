/** @file
 * @brief Address lookup and boxed transformation of nested reflected collections.
 */
#pragma once
#include <lo6rs/reflection/type.hpp>

namespace lo6rs::editor::internal {
/// Checked traversal of borrowed native storage; the caller owns its lifetime.
inline CResult<std::pair<const CType*, const void*>>
locate_value_impl(const CType& root_type, const void* value_ptr, std::span<const std::size_t> path,
                  CCallStackDebugContext& ctx) {
    using Result = CResult<std::pair<const CType*, const void*>>;
    if (!value_ptr)
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null collection root"));
    auto type_ptr = &root_type;
    for (auto i : path) {
        CCallStackDebugContext::CFrame frame(ctx,
                                             {"locate collection element " + std::to_string(i)});
        const auto* element_ptr = type_ptr->elementType();
        if (!element_ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION, "not a collection"));
        const auto address = type_ptr->elementAddressImpl(value_ptr, i, ctx);
        if (address.encounteredError())
            return Result::propagateFailure(address);
        value_ptr = address.value();
        type_ptr = element_ptr;
    }
    return std::pair{type_ptr, value_ptr};
}
/// Reconstruct the complete root privately. The edit callback returns a
/// staged replacement, and every intermediate descriptor checks its children.
template <class Edit>
CResult<memory::any> transform_path_impl(const CType& type, const memory::any& value,
                                         std::span<const std::size_t> path, const Edit& edit,
                                         CCallStackDebugContext& ctx) {
    using Result = CResult<memory::any>;
    if (path.empty())
        return edit(type, value, ctx);
    CCallStackDebugContext::CFrame frame(
        ctx, {"transform collection element " + std::to_string(path.front())});
    const auto* element_ptr = type.elementType();
    if (!element_ptr)
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION, "not a collection"));
    auto snapshot = type.elementsImpl(value, ctx);
    if (snapshot.encounteredError())
        return Result::propagateFailure(snapshot);
    auto items = ::lo6rs::detail::take_fresh_success(std::move(snapshot));
    if (path.front() >= items.size())
        LO6RS_FAIL(ctx,
                   CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "collection index out of range"));
    auto replacement =
        transform_path_impl(*element_ptr, items[path.front()], path.subspan(1), edit, ctx);
    if (replacement.encounteredError())
        return replacement;
    items[path.front()] = ::lo6rs::detail::take_fresh_success(std::move(replacement));
    return type.composeImpl(items, ctx);
}
/// Follow a reflected collection path without retaining a borrowed address.
inline std::pair<const CType*, const void*>
locate_value(const CType& root_type, const void* value_ptr, std::span<const std::size_t> path) {
    auto type_ptr = &root_type;
    for (auto i : path) {
        auto element_ptr = type_ptr->elementType();
        if (!element_ptr)
            throw std::invalid_argument("not a collection");
        value_ptr = type_ptr->elementAddress(value_ptr, i);
        type_ptr = element_ptr;
    }
    return {type_ptr, value_ptr};
}
template <class Edit>
memory::any transform_path(const CType& type, const memory::any& value,
                           std::span<const std::size_t> path, const Edit& edit) {
    if (path.empty())
        return edit(type, value);
    auto element_ptr = type.elementType();
    if (!element_ptr)
        throw std::invalid_argument("not a collection");
    auto items = type.elements(value);
    auto& item = items.at(path.front());
    item = transform_path(*element_ptr, item, path.subspan(1), edit);
    return type.compose(items);
}
} // namespace lo6rs::editor::internal
