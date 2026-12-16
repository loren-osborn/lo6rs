/** @file
 * @brief Result-native reflected collection traversal with semantic element descriptors.
 */
#pragma once
#include <lo6rs/reflection/native_type.hpp>

namespace lo6rs::detail {
using CollectionStatus = CType::OperationResult;

// Snapshot via the semantic element descriptor, not a raw any copy. This
// preserves provider-backed values and custom semantic snapshot behavior.
template <class Storage, class Descriptor>
CResult<std::vector<memory::any>> collection_elements_impl(const Descriptor& descriptor,
                                                           const memory::any& boxed,
                                                           CCallStackDebugContext& ctx) {
    using Result = CResult<std::vector<memory::any>>;
    const auto* ptr = memory::any_cast<Storage>(&boxed);
    if (!ptr)
        LO6RS_FAIL(ctx,
                   CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE, "wrong boxed collection type"));
    const auto count = descriptor.capElementCountImpl(ptr, ctx);
    if (count.encounteredError())
        return Result::propagateFailure(count);
    std::vector<memory::any> values;
    values.reserve(count.value());
    for (std::size_t i = 0; i < count.value(); ++i) {
        CCallStackDebugContext::CFrame frame(ctx, {"copy collection element " + std::to_string(i)});
        const auto address = descriptor.capElementAddressImpl(ptr, i, ctx);
        if (address.encounteredError())
            return Result::propagateFailure(address);
        auto value = descriptor.capElementType()->copyValueImpl(address.value(), ctx);
        if (value.encounteredError())
            return Result::propagateFailure(value);
        values.push_back(take_fresh_success(std::move(value)));
    }
    return values;
}
template <class T>
CResult<T> copy_collection_element_impl(const CType& element, const memory::any& value,
                                        CCallStackDebugContext& ctx) {
    const auto* ptr = memory::any_cast<T>(&value);
    if (!ptr)
        LO6RS_FAIL(
            ctx, CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE, "wrong boxed collection element"));
    const auto valid = element.validateImpl(ptr, ctx);
    if (valid.encounteredError())
        return CResult<T>::propagateFailure(valid);
    auto copied = element.copyValueImpl(ptr, ctx);
    if (copied.encounteredError())
        return CResult<T>::propagateFailure(copied);
    auto boxed = take_fresh_success(std::move(copied));
    auto* copied_ptr = memory::any_cast<T>(&boxed);
    if (!copied_ptr)
        LO6RS_FAIL(
            ctx, CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE, "wrong boxed collection snapshot"));
    return std::move(*copied_ptr);
}

// These operations borrow existing elements. No native CCodec shortcut can
// bypass a semantic descriptor, including nested bounded scalar descriptors.
inline CollectionStatus validate_reflected_items(const CType& element, std::size_t count,
                                                 const auto& address, CCallStackDebugContext& ctx,
                                                 bool replacement_bool) {
    for (std::size_t i = 0; i < count; ++i) {
        CCallStackDebugContext::CFrame frame(ctx, {"collection element " + std::to_string(i)});
        const auto status = replacement_bool ? element.requireReadReplacementImpl(address(i), ctx)
                                             : element.validateImpl(address(i), ctx);
        if (status.encounteredError())
            return status;
    }
    return std::monostate{};
}
inline CollectionStatus write_reflected_items(std::ostream& out, const CType& element,
                                              std::size_t count, const auto& address,
                                              const serialization::CFormat& f,
                                              const serialization::CContext& c,
                                              CCallStackDebugContext& ctx) {
    using namespace serialization::detail;
    CCallStackDebugContext::CFrame frame(
        ctx, {"reflected collection write", {}, std::string(c.field().m_name)});
    const auto nested = c.sequenceElementImpl(ctx);
    if (nested.encounteredError())
        return CollectionStatus::propagateFailure(nested);
    if (!element.supportsResultIO(f, nested.value()))
        LO6RS_FAIL(ctx,
                   CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION, "element codec not migrated"));
    if (count > c.limits().m_maxCollection)
        LO6RS_FAIL(ctx, CError("collection limit exceeded"));
    const auto valid = validate_reflected_items(element, count, address, ctx, false);
    if (valid.encounteredError())
        return valid;
    const auto opening = sequence_begin_impl(out, f, count, c, ctx);
    if (opening.encounteredError())
        return opening;
    for (std::size_t i = 0; i < count; ++i) {
        CCallStackDebugContext::CFrame item_frame(
            ctx, {"write collection element " + std::to_string(i)});
        const auto begin = sequence_item_begin_impl(out, f, c, i, ctx);
        if (begin.encounteredError())
            return begin;
        const auto value = element.writeImpl(out, address(i), f, nested.value(), ctx);
        if (value.encounteredError())
            return value;
        const auto end = sequence_item_end_impl(out, f, c, ctx);
        if (end.encounteredError())
            return end;
    }
    return sequence_end_impl(out, f, c, ctx);
}

// Stage each decoded element privately. Reserve only after checking the actual
// native container extent. The caller publishes the completed storage.
template <class T, class Reserve, class Append>
CollectionStatus read_reflected_items(std::istream& in, const CType& element, std::size_t limit,
                                      const serialization::CFormat& f,
                                      const serialization::CContext& c, CCallStackDebugContext& ctx,
                                      Reserve reserve, Append append) {
    using namespace serialization::detail;
    CCallStackDebugContext::CFrame frame(
        ctx, {"reflected collection read", {}, std::string(c.field().m_name)});
    const auto nested = c.sequenceElementImpl(ctx);
    if (nested.encounteredError())
        return CollectionStatus::propagateFailure(nested);
    if (!element.supportsResultIO(f, nested.value()))
        LO6RS_FAIL(ctx,
                   CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION, "element codec not migrated"));
    auto opened = sequence_reader_impl(in, f, limit, c, ctx);
    if (opened.encounteredError())
        return CollectionStatus::propagateFailure(opened);
    auto cursor = ::lo6rs::detail::take_fresh_success(std::move(opened));
    if (!reserve(cursor.reserveHint()))
        LO6RS_FAIL(ctx, CError("collection allocation extent exceeded"));
    for (std::size_t i = 0;; ++i) {
        const auto more = cursor.nextImpl(ctx);
        if (more.encounteredError())
            return CollectionStatus::propagateFailure(more);
        if (!more.value())
            break;
        CCallStackDebugContext::CFrame item_frame(ctx,
                                                  {"read collection element " + std::to_string(i)});
        const auto begin = cursor.beginItemImpl(ctx);
        if (begin.encounteredError())
            return begin;
        auto boxed = element.readDefaultImpl(in, f, nested.value(), ctx);
        if (boxed.encounteredError())
            return CollectionStatus::propagateFailure(boxed);
        auto value = ::lo6rs::detail::take_fresh_success(std::move(boxed));
        auto* value_ptr = memory::any_cast<T>(&value);
        if (!value_ptr)
            LO6RS_FAIL(
                ctx, CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE, "wrong decoded element type"));
        if (!append(std::move(*value_ptr)))
            LO6RS_FAIL(ctx, CError("collection allocation extent exceeded"));
        const auto end = cursor.itemImpl(ctx);
        if (end.encounteredError())
            return end;
    }
    return cursor.finishImpl(ctx);
}
} // namespace lo6rs::detail
