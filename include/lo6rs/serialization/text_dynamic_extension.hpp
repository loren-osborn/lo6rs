/** @file
 * @brief Optional native Text suffix preserving typed dynamic properties.
 */
#pragma once
#include <lo6rs/formats/text_scalar_read.hpp>
#include <lo6rs/formats/text_names.hpp>
#include <lo6rs/serialization/field_selection.hpp>
#include <lo6rs/serialization/metadata_coverage.hpp>
#include <algorithm>
#include <locale>

namespace lo6rs::serialization {
/// Two explicitly selected spellings for the same tagged dynamic vocabulary.
/// TAG_THEN_VALUE preserves the original extension bytes; TYPE_CALL uses tag(value).
enum class TextDynamicValueSyntax { TAG_THEN_VALUE, TYPE_CALL };

/// A suffix for a complete, self-delimiting Text body. Uses the enclosing
/// stream and its byte budget; callers own staging and publication. The
/// enclosing grammar must reserve '+' at this boundary. Whitespace before
/// the optional marker belongs to this Text boundary, not the next value.
class CTextDynamicExtension {
    TextDynamicValueSyntax m_syntax;
    static void requireNativeText(const CContext& c) {
        if (c.hasRepresentationServices())
            throw CLegacyException("dynamic extension requires native Text grammar");
    }
    // A selected structural document body has exact embedded traversal, but
    // cannot delegate arbitrary dynamic value relationships to the tree reader.
    // Check the declared descriptor, even for an empty collection or null value.
    static void requireDocumentValue(const CType& type, std::size_t depth) {
        if (!depth || type.objectReferenceKind() != ObjectReferenceKind::NONE ||
            type.hasCapability<CObjectCapability>() || type.hasCapability<CListCapability>())
            throw CLegacyException("selected Text body requires value-only dynamic properties");
        switch (type.kind()) {
        case TypeKind::ARRAY:
        case TypeKind::SEQUENCE:
        case TypeKind::OPTIONAL:
            if (const auto* element_ptr = type.elementType())
                return requireDocumentValue(*element_ptr, depth - 1);
            break;
        case TypeKind::ASSOCIATIVE:
            if (type.keyType() && type.mappedType()) {
                requireDocumentValue(*type.keyType(), depth - 1);
                return requireDocumentValue(*type.mappedType(), depth - 1);
            }
            break;
        case TypeKind::VARIANT:
            for (std::size_t i = 0; i < type.alternativeCount(); ++i)
                requireDocumentValue(*type.alternativeType(i), depth - 1);
            return;
        case TypeKind::VALUE:
        case TypeKind::INTEGER:
        case TypeKind::FLOATING:
        case TypeKind::ENUMERATION:
        case TypeKind::BITFIELD:
        case TypeKind::BLOB:
            if (!type.hasCapability<CResourceTraversalCapability>())
                return;
            break;
        default:
            break;
        }
        throw CLegacyException("selected Text body requires value-only dynamic properties");
    }
    static void checkKey(const CClassInfo& cls, std::string_view key) {
        if (key.empty() || key == DYNAMIC_SECTION_NAME || detail::declared_property_name(cls, key))
            throw CLegacyException("invalid or reserved dynamic extension property name");
    }
    static bool consumeMarker(std::istream& in) {
        // Leave the enclosing delimiter untouched, including on bounded EOF.
        if (detail::text_name_lookahead(in) != '+')
            return false;
        in.rdbuf()->sbumpc();
        return true;
    }

public:
    explicit CTextDynamicExtension(
        TextDynamicValueSyntax syntax = TextDynamicValueSyntax::TAG_THEN_VALUE)
        : m_syntax(syntax) {
        if (syntax != TextDynamicValueSyntax::TAG_THEN_VALUE &&
            syntax != TextDynamicValueSyntax::TYPE_CALL)
            throw CLegacyException("unsupported dynamic value syntax");
    }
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
        if (entries.size() > c.limits().m_maxCollection)
            throw CLegacyException("dynamic extension collection limit exceeded");
        memory::Vector<const CDynamicProperty*> sorted;
        for (const auto& entry : entries) {
            checkKey(object.GetClassInfo(), entry.m_key);
            if (detail::context_execution(c).m_bStructuralTextDocumentBody)
                requireDocumentValue(entry.m_value.type(), child.limits().m_maxDepth);
            if (entry.m_key.size() > c.limits().m_maxString ||
                entry.m_tag.size() > c.limits().m_maxString)
                throw CLegacyException("dynamic extension string limit exceeded");
            sorted.push_back(&entry);
        }
        std::sort(sorted.begin(), sorted.end(), [](auto a, auto b) { return a->m_key < b->m_key; });
        detail::literal(out, " + ");
        CText::beginWrite(out);
        for (auto entry_ptr : sorted) {
            CText::fieldWrite(out, entry_ptr->m_key);
            if (m_syntax == TextDynamicValueSyntax::TYPE_CALL) {
                detail::text_name_write(out, entry_ptr->m_tag, c.limits().m_maxString);
                detail::put(out, '(');
            } else {
                detail::quoted_write(out, entry_ptr->m_tag);
                detail::put(out, ' ');
            }
            entry_ptr->m_value.type().write(out, entry_ptr->m_value.address(), format<CText>(),
                                            child);
            if (m_syntax == TextDynamicValueSyntax::TYPE_CALL)
                detail::put(out, ')');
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
            throw CLegacyException("dynamic property mode disabled");
        const auto child = c.nested();
        CText::beginRead(in);
        memory::UnorderedSet<memory::String> keys;
        while (auto key = CText::nextField(in, child)) {
            if (keys.size() >= c.limits().m_maxCollection)
                throw CLegacyException("dynamic extension collection limit exceeded");
            checkKey(cls, *key);
            if (!keys.insert(memory::String(*key)).second)
                throw CLegacyException("duplicate dynamic extension property name");
            const auto tag = m_syntax == TextDynamicValueSyntax::TYPE_CALL
                                 ? detail::required_text_name(in, c.limits().m_maxString)
                                 : detail::quoted_read(in, c.limits().m_maxString);
            const auto* type_ptr = schema_ptr->find(tag);
            if (!type_ptr)
                throw CLegacyException("unregistered dynamic property type: " + tag);
            if (detail::context_execution(c).m_bStructuralTextDocumentBody)
                requireDocumentValue(*type_ptr->m_pType, child.limits().m_maxDepth);
            try {
                if (m_syntax == TextDynamicValueSyntax::TYPE_CALL) {
                    detail::expect(in, '(');
                    detail::CTextTokenBoundary boundary(in, ')');
                    auto value = type_ptr->m_pType->readDefault(in, format<CText>(), child);
                    detail::expect(in, ')');
                    bag.add(*key, tag, value);
                } else {
                    bag.add(*key, tag, type_ptr->m_pType->readDefault(in, format<CText>(), child));
                }
            } catch (const std::out_of_range& error) {
                throw CLegacyException("invalid dynamic extension value: " +
                                       std::string(error.what()));
            } catch (const std::invalid_argument& error) {
                throw CLegacyException("invalid dynamic extension value: " +
                                       std::string(error.what()));
            }
            CText::fieldEndRead(in);
        }
        CText::endRead(in);
        return bag;
    }
};
} // namespace lo6rs::serialization
