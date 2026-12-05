/** @file
 * @brief Capture exactly the consumed bytes of a nonseekable tree stream.
 */
#pragma once
#include <streambuf>
#include <string>
#include <utility>

namespace lo6rs::serialization::detail {
// A capable named format can discover all structural base constraints before
// allocating a placeholder. Capture only the bytes consumed by one root; the
// enclosing CLimitedInput still owns the section/document byte budget.
class TreeCaptureInput final : public std::streambuf {
    std::streambuf* source_;
    std::string m_bytes;

protected:
    int_type underflow() override {
        return source_->sgetc();
    }
    int_type uflow() override {
        auto ch = source_->sbumpc();
        if (!traits_type::eq_int_type(ch, traits_type::eof()))
            m_bytes.push_back(traits_type::to_char_type(ch));
        return ch;
    }
    std::streamsize xsgetn(char* p, std::streamsize n) override {
        if (n <= 0)
            return 0;
        auto read = source_->sgetn(p, n);
        if (read > 0)
            m_bytes.append(p, static_cast<std::size_t>(read));
        return read;
    }

public:
    explicit TreeCaptureInput(std::streambuf* source) : source_(source) {}
    std::string take() {
        return std::move(m_bytes);
    }
};
} // namespace lo6rs::serialization::detail
