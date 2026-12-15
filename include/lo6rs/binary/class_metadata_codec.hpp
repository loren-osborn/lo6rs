/** @file
 * @brief Physical encoding of Binary class metadata strings, counts and type shapes.
 */
#pragma once
#include <lo6rs/binary/configuration.hpp>
#include <lo6rs/binary/io.hpp>

namespace lo6rs::serialization::binary_detail {
/// Borrows one document's prepared codecs and value session. Does not register
/// classes, interpret native definitions or own dictionary state.
class CClassMetadataCodec {
    const CBinaryConfiguration& m_configuration;
    const CStreamIndexCodec& m_index;
    const CStreamValueSession& m_values;

public:
    CClassMetadataCodec(const CBinaryConfiguration& configuration, const CStreamIndexCodec& index,
                        const CStreamValueSession& values)
        : m_configuration(configuration), m_index(index), m_values(values) {}
    const CStreamIndexCodec& index() const noexcept {
        return m_configuration.m_pClassIndexComponent ? *m_configuration.m_pClassIndexComponent
                                                      : m_index;
    }
    void writeString(std::ostream& out, std::string_view value, const CContext& c,
                     StreamStringRole role) const {
        if (const auto& codec_ptr = m_configuration.m_pClassStringComponent) {
            if (value.size() > c.limits().m_maxString)
                throw CLegacyException("class dictionary string limit exceeded");
            codec_ptr->write(out, value, c, {});
        } else
            m_values.writeString(out, value, c, role);
    }
    std::string readString(std::istream& in, const CContext& c, StreamStringRole role) const {
        if (const auto& codec_ptr = m_configuration.m_pClassStringComponent) {
            auto result = codec_ptr->read(in, c, {});
            if (!in || result.size() > c.limits().m_maxString)
                throw CLegacyException("class dictionary string limit exceeded");
            return result;
        }
        return m_values.readString(in, c, role);
    }
    void writeType(std::ostream& out, const CBinaryTypeLayout& t, const CContext& c,
                   std::size_t depth) const {
        if (!depth || t.m_tag.empty() || t.m_settings.size() > c.limits().m_maxCollection ||
            t.m_children.size() > c.limits().m_maxCollection)
            throw CLegacyException("invalid binary type description");
        writeString(out, t.m_tag, c, StreamStringRole::SCHEMA);
        index().write(out, t.m_settings.size());
        for (auto& setting : t.m_settings)
            writeString(out, setting, c, StreamStringRole::SCHEMA);
        index().write(out, t.m_children.size());
        for (auto& child : t.m_children)
            writeType(out, child, c, depth - 1);
    }
    CBinaryTypeLayout readType(std::istream& in, const CContext& c, std::size_t depth) const {
        if (!depth)
            throw CLegacyException("binary type description depth exceeded");
        CBinaryTypeLayout t{readString(in, c, StreamStringRole::SCHEMA), {}, {}};
        if (t.m_tag.empty())
            throw CLegacyException("empty binary type tag");
        auto n = read_dictionary_count(in, index(), c);
        for (std::size_t i = 0; i < n; ++i)
            t.m_settings.push_back(readString(in, c, StreamStringRole::SCHEMA));
        n = read_dictionary_count(in, index(), c);
        for (std::size_t i = 0; i < n; ++i)
            t.m_children.push_back(readType(in, c, depth - 1));
        return t;
    }
};
} // namespace lo6rs::serialization::binary_detail
