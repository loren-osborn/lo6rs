/** @file
 * @brief Optional native Text suffix preserving typed dynamic properties.
 */
#pragma once
#include <lo6rs/serialization/field_selection.hpp>
#include <lo6rs/serialization/metadata_coverage.hpp>
#include <algorithm>
#include <locale>

namespace lo6rs::serialization {
/// A suffix for a complete, self-delimiting Text body. Uses the enclosing
/// stream and its byte budget; callers own staging and publication. The
/// enclosing grammar must reserve '+' at this boundary. Whitespace before
/// the optional marker belongs to this Text boundary, not the next value.
class CTextDynamicExtension {
    static void requireNativeText(const CContext& c) {
        if (c.hasRepresentationServices())
            throw CError("dynamic extension requires native Text grammar");
    }
    static void checkKey(const CClassInfo& cls, std::string_view key) {
        if (key.empty() || key == DYNAMIC_SECTION_NAME || detail::declared_property_name(cls, key))
            throw CError("invalid or reserved dynamic extension property name");
    }
    static bool consumeMarker(std::istream& in) {
        if (!in)
            throw CError("dynamic extension source is not readable");
        // Do not set eofbit when a bounded record ends immediately after its
        // primary value. Leave an enclosing delimiter untouched.
        auto* buffer_ptr = in.rdbuf();
        auto& facet = std::use_facet<std::ctype<char>>(in.getloc());
        auto ch = buffer_ptr->sgetc();
        while (ch != std::char_traits<char>::eof() &&
               facet.is(std::ctype_base::space, static_cast<char>(ch))) {
            buffer_ptr->sbumpc();
            ch = buffer_ptr->sgetc();
        }
        if (ch != '+')
            return false;
        buffer_ptr->sbumpc();
        return true;
    }

public:
    static constexpr CObjectMetadataCoverage metadataCoverage() noexcept {
        return CObjectMetadataCoverage::reflectedFields(RetainedDataCoverage::NONE);
    }
    void write(std::ostream& out, const CObject& object, const CContext& c) const {
        metadataCoverage().requireDynamicProperties(object);
        const auto entries = object.dynamicProperties();
        if (entries.empty())
            return;
        requireNativeText(c);
        const auto child = c.nested();
        if (entries.size() > c.m_maxCollection)
            throw CError("dynamic extension collection limit exceeded");
        memory::Vector<const CDynamicProperty*> sorted;
        for (const auto& entry : entries) {
            checkKey(object.classInfo(), entry.m_key);
            if (entry.m_key.size() > c.m_maxString || entry.m_tag.size() > c.m_maxString)
                throw CError("dynamic extension string limit exceeded");
            sorted.push_back(&entry);
        }
        std::sort(sorted.begin(), sorted.end(), [](auto a, auto b) { return a->m_key < b->m_key; });
        detail::literal(out, " + ");
        CText::beginWrite(out);
        for (auto entry_ptr : sorted) {
            CText::fieldWrite(out, entry_ptr->m_key);
            detail::quoted_write(out, entry_ptr->m_tag);
            detail::put(out, ' ');
            entry_ptr->m_value.type().write(out, entry_ptr->m_value.address(), format<CText>(), child);
            CText::fieldEndWrite(out);
        }
        CText::endWrite(out);
    }
    CDynamicPropertyBag read(std::istream& in, const CClassInfo& cls, const CContext& c) const {
        CDynamicPropertyBag bag;
        if (!consumeMarker(in))
            return bag;
        requireNativeText(c);
        const auto* schema_ptr = dynamic_property_schema();
        if (!schema_ptr)
            throw CError("dynamic property mode disabled");
        const auto child = c.nested();
        CText::beginRead(in);
        memory::UnorderedSet<memory::String> keys;
        while (auto key = CText::nextField(in, child)) {
            if (keys.size() >= c.m_maxCollection)
                throw CError("dynamic extension collection limit exceeded");
            checkKey(cls, *key);
            if (!keys.insert(memory::String(*key)).second)
                throw CError("duplicate dynamic extension property name");
            const auto tag = detail::quoted_read(in, c.m_maxString);
            const auto* type_ptr = schema_ptr->find(tag);
            if (!type_ptr)
                throw CError("unregistered dynamic property type: " + tag);
            try {
                bag.add(*key, tag, type_ptr->m_pType->readDefault(in, format<CText>(), child));
            } catch (const std::out_of_range& error) {
                throw CError("invalid dynamic extension value: " + std::string(error.what()));
            } catch (const std::invalid_argument& error) {
                throw CError("invalid dynamic extension value: " + std::string(error.what()));
            }
            CText::fieldEndRead(in);
        }
        CText::endRead(in);
        return bag;
    }
};
} // namespace lo6rs::serialization
