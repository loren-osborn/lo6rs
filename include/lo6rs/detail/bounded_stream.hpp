/** @file
 * @brief Nonseekable byte-budget stream buffers shared by graph and payload I/O.
 */
#pragma once
#include <algorithm>
#include <cstddef>
#include <streambuf>

namespace lo6rs::serialization::detail {
// No seeking or buffering ahead: consecutive graphs can share a transport.
class LimitedOutput final : public std::streambuf {
    std::streambuf* target_;
    std::size_t& remaining_;

protected:
    int_type overflow(int_type ch) override {
        if (traits_type::eq_int_type(ch, traits_type::eof()))
            return traits_type::not_eof(ch);
        if (!remaining_)
            return traits_type::eof();
        auto result = target_->sputc(traits_type::to_char_type(ch));
        if (!traits_type::eq_int_type(result, traits_type::eof()))
            --remaining_;
        return result;
    }
    std::streamsize xsputn(const char* p, std::streamsize n) override {
        if (n < 0 || static_cast<std::size_t>(n) > remaining_)
            return 0;
        auto done = target_->sputn(p, n);
        remaining_ -= static_cast<std::size_t>(done);
        return done;
    }

public:
    LimitedOutput(std::streambuf* target, std::size_t& remaining)
        : target_(target), remaining_(remaining) {}
};
class LimitedInput final : public std::streambuf {
    std::streambuf* source_;
    std::size_t remaining_;

protected:
    int_type underflow() override {
        return remaining_ ? source_->sgetc() : traits_type::eof();
    }
    int_type uflow() override {
        if (!remaining_)
            return traits_type::eof();
        auto ch = source_->sbumpc();
        if (!traits_type::eq_int_type(ch, traits_type::eof()))
            --remaining_;
        return ch;
    }
    std::streamsize xsgetn(char* p, std::streamsize n) override {
        if (n <= 0)
            return 0;
        auto take = std::min(static_cast<std::size_t>(n), remaining_);
        auto done = source_->sgetn(p, static_cast<std::streamsize>(take));
        remaining_ -= static_cast<std::size_t>(done);
        return done;
    }

public:
    LimitedInput(std::streambuf* source, std::size_t remaining)
        : source_(source), remaining_(remaining) {}
    std::size_t remaining() const noexcept {
        return remaining_;
    }
};
} // namespace lo6rs::serialization::detail
