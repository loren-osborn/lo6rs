/** @file
 * @brief Result-native default and legacy counted Text collection grammars.
 */
#pragma once
#include <lo6rs/formats/numbers.hpp>
#include <lo6rs/formats/text_layout.hpp>

namespace lo6rs::serialization::detail {
// The native grammars use fixed tokens. Configured physical collection policies
// take precedence and may instead consult the operation's lexical vocabulary.
template <bool Counted> class CNativeTextSequence final : public CStreamCollectionAccess {
    using Status = CResult<std::monostate>;
    using Count = CResult<std::optional<std::size_t>>;

public:
    static const CNativeTextSequence& instance() {
        static const CNativeTextSequence policy;
        return policy;
    }
    Status beginWriteImpl(std::ostream& out, std::size_t n, const CContext&,
                          CCallStackDebugContext& context) const override {
        if constexpr (!Counted) {
            const auto depth = out.iword(text_depth_slot());
            if (depth < 0 || depth == std::numeric_limits<long>::max())
                LO6RS_FAIL(context, CError("invalid Text indentation depth"));
            auto status = write_byte_impl(out, '[', context);
            if (status.encounteredError())
                return status;
            out.iword(text_depth_slot()) = depth + 1;
            out.iword(text_empty_slot()) = 1;
            return std::monostate{};
        } else {
            auto status = write_byte_impl(out, '[', context);
            if (status.encounteredError())
                return status;
            auto count = number_write_impl(out, n, context);
            if (count.encounteredError())
                return count;
            return write_byte_impl(out, ';', context);
        }
    }
    Status itemBeginWriteImpl(std::ostream& out, const CContext&, std::size_t,
                              CCallStackDebugContext& context) const override {
        if constexpr (!Counted) {
            auto status = text_line_impl(out, "    ", out.iword(text_depth_slot()), context);
            if (status.encounteredError())
                return status;
            out.iword(text_empty_slot()) = 0;
        }
        return std::monostate{};
    }
    Status itemEndWriteImpl(std::ostream& out, const CContext&,
                            CCallStackDebugContext& context) const override {
        auto status = write_byte_impl(out, ';', context);
        if constexpr (!Counted)
            if (status.hasValue())
                out.iword(text_empty_slot()) = 0;
        return status;
    }
    Status endWriteImpl(std::ostream& out, const CContext&,
                        CCallStackDebugContext& context) const override {
        if constexpr (!Counted) {
            const auto depth = out.iword(text_depth_slot());
            if (depth <= 0)
                LO6RS_FAIL(context, CError("invalid Text indentation depth"));
            if (!out.iword(text_empty_slot())) {
                auto status = text_line_impl(out, "    ", depth - 1, context);
                if (status.encounteredError())
                    return status;
            }
            auto status = write_byte_impl(out, ']', context);
            if (status.encounteredError())
                return status;
            out.iword(text_depth_slot()) = depth - 1;
            out.iword(text_empty_slot()) = 0;
            return std::monostate{};
        } else
            return write_byte_impl(out, ']', context);
    }
    Count beginReadImpl(std::istream& in, const CContext&,
                        CCallStackDebugContext& context) const override {
        auto status = expect_delimiter_impl(in, '[', context);
        if (status.encounteredError())
            return Count::propagateFailure(status);
        if constexpr (Counted) {
            auto count = read_text_number_impl<std::size_t>(in, context);
            if (count.encounteredError())
                return Count::propagateFailure(count);
            auto separator = expect_delimiter_impl(in, ';', context);
            if (separator.encounteredError())
                return Count::propagateFailure(separator);
            return std::optional{count.value()};
        } else
            return std::optional<std::size_t>{};
    }
    CResult<bool> hasItemImpl(std::istream& in, const CContext&,
                              CCallStackDebugContext& context) const override {
        if constexpr (Counted)
            LO6RS_FAIL(context, CError("counted Text does not probe for items"));
        int byte{};
        if (!skip_text_whitespace(in) || !peek_text_token(in, byte))
            LO6RS_FAIL(context, byte_read_error(in));
        if (byte == EOF)
            LO6RS_FAIL(context, CError("truncated sequence"));
        return byte != ']';
    }
    Status itemBeginReadImpl(std::istream&, const CContext&, std::size_t,
                             CCallStackDebugContext&) const override {
        return std::monostate{};
    }
    Status itemEndReadImpl(std::istream& in, const CContext&,
                           CCallStackDebugContext& context) const override {
        return expect_delimiter_impl(in, ';', context);
    }
    Status endReadImpl(std::istream& in, const CContext&,
                       CCallStackDebugContext& context) const override {
        return expect_delimiter_impl(in, ']', context);
    }
};
} // namespace lo6rs::serialization::detail
