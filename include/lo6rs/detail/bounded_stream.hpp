/** @file
 * @brief Nonseekable byte-budget stream buffers shared by graph and payload I/O.
 */
#pragma once
#include <algorithm>
#include <cstddef>
#include <streambuf>

namespace lo6rs::serialization::detail {
// No seeking or buffering ahead: consecutive graphs can share a transport.
class CLimitedOutput final : public std::streambuf {
    std::streambuf* m_pTarget;
    std::size_t& m_remaining;

protected:
    int_type overflow(int_type ch) override {
        if (traits_type::eq_int_type(ch, traits_type::eof()))
            return traits_type::not_eof(ch);
        if (!m_remaining)
            return traits_type::eof();
        auto result = m_pTarget->sputc(traits_type::to_char_type(ch));
        if (!traits_type::eq_int_type(result, traits_type::eof()))
            --m_remaining;
        return result;
    }
    std::streamsize xsputn(const char* buffer_ptr, std::streamsize n) override {
        if (n < 0 || static_cast<std::size_t>(n) > m_remaining)
            return 0;
        auto done = m_pTarget->sputn(buffer_ptr, n);
        m_remaining -= static_cast<std::size_t>(done);
        return done;
    }

public:
    CLimitedOutput(std::streambuf* target_ptr, std::size_t& remaining)
        : m_pTarget(target_ptr), m_remaining(remaining) {}
};
class CLimitedInput final : public std::streambuf {
    std::streambuf* m_pSource;
    std::size_t m_remaining;

protected:
    int_type underflow() override {
        return m_remaining ? m_pSource->sgetc() : traits_type::eof();
    }
    int_type uflow() override {
        if (!m_remaining)
            return traits_type::eof();
        auto ch = m_pSource->sbumpc();
        if (!traits_type::eq_int_type(ch, traits_type::eof()))
            --m_remaining;
        return ch;
    }
    std::streamsize xsgetn(char* buffer_ptr, std::streamsize n) override {
        if (n <= 0)
            return 0;
        auto take = std::min(static_cast<std::size_t>(n), m_remaining);
        auto done = m_pSource->sgetn(buffer_ptr, static_cast<std::streamsize>(take));
        m_remaining -= static_cast<std::size_t>(done);
        return done;
    }

public:
    CLimitedInput(std::streambuf* source_ptr, std::size_t remaining)
        : m_pSource(source_ptr), m_remaining(remaining) {}
    std::size_t remaining() const noexcept {
        return m_remaining;
    }
};
} // namespace lo6rs::serialization::detail
