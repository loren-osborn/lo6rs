/** @file
 * @brief Standalone ordered class dictionary storage, independent of native bindings.
 */
#pragma once
#include <lo6rs/binary/dictionary_storage.hpp>
#include <lo6rs/binary/schema_fingerprints.hpp>

namespace lo6rs::serialization {
/** Counted parent-first class layouts with independently chosen metadata codecs.
 * This representation contains class descriptions, not native factories or the
 * separate dynamic-property vocabulary. Parent references are slot plus one,
 * zero for no parent. The enclosing application selects the agreed codec and
 * physical extent. Loading a dictionary does not install any native classes.
 */
class CStoredClassDictionaryCodec {
    std::shared_ptr<const CStreamIndexCodec> m_pCount;
    std::shared_ptr<const CStreamStringCodec> m_pText;
    void putCount(std::ostream& out, std::size_t count, const CContext& c) const {
        if (count > c.limits().m_maxCollection)
            throw CLegacyException("stored class dictionary collection limit exceeded");
        m_pCount->write(out, count);
        if (!out)
            throw CLegacyException("stored class dictionary count write failed");
    }
    std::size_t getCount(std::istream& in, const CContext& c) const {
        auto count = binary_detail::read_dictionary_count(in, *m_pCount, c);
        if (!in)
            throw CLegacyException("invalid stored class dictionary count");
        return count;
    }
    void putText(std::ostream& out, std::string_view text, const CContext& c) const {
        if (text.size() > c.limits().m_maxString)
            throw CLegacyException("stored class metadata string limit exceeded");
        m_pText->write(out, text, c, {});
        if (!out)
            throw CLegacyException("stored class metadata write failed");
    }
    std::string getText(std::istream& in, const CContext& c) const {
        auto result = m_pText->read(in, c, {});
        if (!in || result.size() > c.limits().m_maxString)
            throw CLegacyException("invalid stored class metadata string");
        return result;
    }
    void putType(std::ostream& out, const CBinaryTypeLayout& type, const CContext& c,
                 std::size_t depth) const {
        if (!depth || type.m_tag.empty())
            throw CLegacyException("invalid stored class type description");
        putText(out, type.m_tag, c);
        putCount(out, type.m_settings.size(), c);
        for (const auto& setting : type.m_settings)
            putText(out, setting, c);
        putCount(out, type.m_children.size(), c);
        for (const auto& child : type.m_children)
            putType(out, child, c, depth - 1);
    }
    CBinaryTypeLayout getType(std::istream& in, const CContext& c, std::size_t depth) const {
        if (!depth)
            throw CLegacyException("stored class type depth exceeded");
        CBinaryTypeLayout type{getText(in, c), {}, {}};
        if (type.m_tag.empty())
            throw CLegacyException("empty stored class type tag");
        auto n = getCount(in, c);
        for (std::size_t i = 0; i < n; ++i)
            type.m_settings.push_back(getText(in, c));
        n = getCount(in, c);
        for (std::size_t i = 0; i < n; ++i)
            type.m_children.push_back(getType(in, c, depth - 1));
        return type;
    }
    static void validate(std::span<const CBinaryClassLayout> entries, const CContext& c) {
        if (entries.size() > c.limits().m_maxCollection)
            throw CLegacyException("stored class dictionary count limit exceeded");
        // Canonical validation includes ordered ancestry, unique inherited fields,
        // recursive type depth and canonical byte budget, independent of encoding.
        (void)canonical_class_dictionary(entries,
                                         {c.limits().m_maxGraphBytes, c.limits().m_maxDepth});
        memory::Vector<std::size_t> flattened;
        for (const auto& entry : entries) {
            auto inherited = entry.m_parent ? flattened[*entry.m_parent] : 0;
            if (entry.m_properties.size() > c.limits().m_maxCollection - inherited)
                throw CLegacyException("stored class inherited property limit exceeded");
            flattened.push_back(inherited + entry.m_properties.size());
        }
    }

public:
    CStoredClassDictionaryCodec(std::shared_ptr<const CStreamIndexCodec> count_ptr,
                                std::shared_ptr<const CStreamStringCodec> text_ptr)
        : m_pCount(std::move(count_ptr)), m_pText(std::move(text_ptr)) {
        binary_detail::validate_stored_dictionary_codecs(m_pCount, m_pText);
    }
    StreamRepresentation representation() const noexcept {
        return binary_detail::stored_dictionary_representation(*m_pCount, *m_pText);
    }
    std::string encode(const memory::Vector<CBinaryClassLayout>& entries,
                       const CContext& c = {}) const {
        validate(entries, c);
        std::stringbuf buffer;
        auto remaining = c.limits().m_maxGraphBytes;
        detail::CLimitedOutput limited(&buffer, remaining);
        std::ostream out(&limited);
        putCount(out, entries.size(), c);
        for (const auto& entry : entries) {
            putText(out, entry.m_name, c);
            putCount(out, entry.m_parent ? *entry.m_parent + 1 : 0, c);
            putCount(out, entry.m_properties.size(), c);
            for (const auto& property : entry.m_properties) {
                putText(out, property.m_name, c);
                putType(out, property.m_type, c, c.limits().m_maxDepth);
            }
        }
        return std::move(buffer).str();
    }
    /// Stage before output; transport failure may publish a partial byte sequence.
    void write(std::ostream& out, const memory::Vector<CBinaryClassLayout>& entries,
               const CContext& c = {}) const {
        detail::literal(out, encode(entries, c));
        if (!out)
            throw CLegacyException("stored class dictionary transport failed");
    }
    /// Read exactly one bounded extent; no seek or native class installation.
    memory::Vector<CBinaryClassLayout> read(std::istream& in, std::size_t extent,
                                            const CContext& c = {}) const {
        if (!in || extent > c.limits().m_maxGraphBytes)
            throw CLegacyException("stored class dictionary physical limit exceeded");
        detail::CLimitedInput limited(in.rdbuf(), extent);
        std::istream bounded(&limited);
        auto n = getCount(bounded, c);
        memory::Vector<CBinaryClassLayout> result;
        for (std::size_t i = 0; i < n; ++i) {
            auto name = getText(bounded, c);
            auto parent = getCount(bounded, c);
            if (name.empty() || parent > i)
                throw CLegacyException("invalid stored class identity or parent");
            CBinaryClassLayout entry{std::move(name),
                                     parent ? std::optional<std::size_t>(parent - 1) : std::nullopt,
                                     {}};
            auto count = getCount(bounded, c);
            for (std::size_t j = 0; j < count; ++j)
                entry.m_properties.push_back(
                    {getText(bounded, c), getType(bounded, c, c.limits().m_maxDepth)});
            result.push_back(std::move(entry));
        }
        if (limited.remaining())
            throw CLegacyException("stored class dictionary extent mismatch");
        binary_detail::require_end(bounded);
        validate(result, c);
        return result;
    }
    memory::Vector<CBinaryClassLayout> decode(std::string_view bytes,
                                              const CContext& c = {}) const {
        if (bytes.size() > c.limits().m_maxGraphBytes)
            throw CLegacyException("stored class dictionary physical limit exceeded");
        std::istringstream in{std::string(bytes)};
        return read(in, bytes.size(), c);
    }
};
/// Decode a host-selected storage source as the existing ordered class provider.
inline CExternalClassDictionaryProvider
stored_class_dictionary_provider(std::shared_ptr<const CStoredClassDictionaryCodec> codec_ptr,
                                 CExternalDictionaryBytesProvider source) {
    if (!codec_ptr || !source)
        throw CLegacyException("missing stored class dictionary source");
    return [codec_ptr = std::move(codec_ptr), source = std::move(source)](
               const CContext& c) -> std::optional<memory::Vector<CBinaryClassLayout>> {
        auto bytes = source(c);
        if (!bytes)
            return std::nullopt;
        return codec_ptr->decode(*bytes, c);
    };
}
} // namespace lo6rs::serialization
