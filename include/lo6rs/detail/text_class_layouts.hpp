/** @file
 * @brief Selected Text class layout inventory and exact host shape comparison.
 */
#pragma once
#include <lo6rs/binary/class_dictionary_storage.hpp>
#include <lo6rs/binary/type_description.hpp>
#include <lo6rs/event.hpp>
#include <lo6rs/serialization/field_selection.hpp>
#include <lo6rs/reflection/scalar_types.hpp>
#include <algorithm>
#include <bit>

namespace lo6rs::serialization {
/// Layout conflicts are independent of inventory coverage and field recovery.
enum class TextClassLayoutMismatchPolicy { REQUIRE_MATCH, ALLOW_MISMATCH };
/// A trusted host can request another comparison, accept evidence, or reject.
enum class TextClassLayoutMismatchAction { RECHECK, ACCEPT, REJECT };
/** Borrowed evidence for one conflicting known class. The selected properties
 * describe its current effective serialization profile, not native offsets.
 * Empty parent names denote no parent. All views expire when the callback returns.
 * This transient diagnostic is inspection-only, not a serializable event payload.
 */
struct CTextClassLayoutMismatch : CEvent {
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CTextClassLayoutMismatch, CEvent);
    const CClassInfo& m_class;
    const CBinaryClassLayout& m_stored;
    std::string_view m_storedParent;
    std::string_view m_selectedParent;
    std::span<const CBinaryPropertyLayout> m_selectedProperties;

    CTextClassLayoutMismatch(const CClassInfo& cls, const CBinaryClassLayout& stored,
                             std::string_view stored_parent, std::string_view selected_parent,
                             std::span<const CBinaryPropertyLayout> selected_properties)
        : m_class(cls), m_stored(stored), m_storedParent(stored_parent),
          m_selectedParent(selected_parent), m_selectedProperties(selected_properties) {}
};
inline const CClassInfo& CTextClassLayoutMismatch::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto builder_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr,
        CName{"lo6rs::serialization::CTextClassLayoutMismatch", "Text Class Layout Mismatch"},
        &CEvent::GetStaticClassInfo, &CTextClassLayoutMismatch::GetStaticClassInfo);
    builder_ptr->markInspectionOnly();
    builder_ptr->setNativeObjectType<CTextClassLayoutMismatch>();
    lo6rs::detail::register_native_class(*builder_ptr, true);
    owner_ptr = std::move(builder_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
namespace detail {
[[maybe_unused]] inline const bool TEXT_LAYOUT_MISMATCH_REGISTRATION =
    ((void)CTextClassLayoutMismatch::GetStaticClassInfo(), true);
}
/// Synchronous trusted handler; use the active context to stage a shim.
using TextClassLayoutMismatchHandler =
    std::function<TextClassLayoutMismatchAction(const CTextClassLayoutMismatch&, const CContext&)>;
} // namespace lo6rs::serialization

namespace lo6rs::serialization::detail {
enum class TextLayoutEvidence { SHAPE, EXTENDED, SCALAR_AND_BITFIELD };
// Revision 4 extends the existing recursive shapes without changing Binary
// or revision 3. Exact numeric metadata must not pass through long double
// (which cannot represent all uint64_t values on every supported compiler).
template <class T> bool append_text_numeric_bounds(const CType& type, CBinaryTypeLayout& shape) {
    const auto* numeric_ptr = [&] {
        if constexpr (std::is_integral_v<T>)
            return object_cast<const CIntegerType<T>>(&type);
        else
            return object_cast<const CFloatType<T>>(&type);
    }();
    if (!numeric_ptr)
        return false;
    if constexpr (std::is_integral_v<T>) {
        shape.m_settings.emplace_back("bounds-default");
        for (T value :
             {numeric_ptr->minimum(), numeric_ptr->maximum(), numeric_ptr->initialValue()})
            shape.m_settings.push_back(std::to_string(value));
    } else {
        static_assert(std::numeric_limits<T>::is_iec559);
        using Word = std::conditional_t<sizeof(T) == 4, std::uint32_t, std::uint64_t>;
        shape.m_settings.emplace_back("bounds-default-bits");
        for (T value :
             {numeric_ptr->minimum(), numeric_ptr->maximum(), numeric_ptr->initialValue()})
            shape.m_settings.push_back(std::to_string(std::bit_cast<Word>(value)));
    }
    return true;
}

// Recognize only known descriptors; a custom subclass can impose other
// constraints even when its native storage type is identical.
template <class T> bool append_text_scalar_default(const CType& type, CBinaryTypeLayout& shape) {
    if (!object_cast<const CNativeType<T>>(&type) &&
        !object_cast<const CDefaultValueType<T>>(&type))
        return false;
    const auto value = memory::any_cast<T>(type.defaultValue());
    shape.m_settings.emplace_back("default");
    if constexpr (std::same_as<T, bool>)
        shape.m_settings.emplace_back(value ? "true" : "false");
    else
        shape.m_settings.emplace_back(value.data(), value.size());
    return true;
}

inline void append_text_scalar_metadata(const CType& type, CBinaryTypeLayout& shape) {
    if (shape.m_tag == "bool") {
        if (!append_text_scalar_default<bool>(type, shape))
            shape.m_settings.emplace_back("shape-only");
    } else if (shape.m_tag == "string") {
        if (!append_text_scalar_default<std::string>(type, shape) &&
            !append_text_scalar_default<memory::String>(type, shape) &&
            !append_text_scalar_default<std::pmr::string>(type, shape))
            shape.m_settings.emplace_back("shape-only");
    } else if (shape.m_tag == "cstring") {
        if (const auto* descriptor_ptr = object_cast<const CStringType>(&type)) {
            const auto value = memory::any_cast<CString>(type.defaultValue());
            shape.m_settings.emplace_back("byte-limit-default");
            shape.m_settings.push_back(std::to_string(descriptor_ptr->maxBytes()));
            if (value.value()) {
                shape.m_settings.emplace_back("value");
                shape.m_settings.emplace_back(value.value()->data(), value.value()->size());
            } else
                shape.m_settings.emplace_back("null");
        } else
            shape.m_settings.emplace_back("shape-only");
    }
}

inline void extend_text_type_shape(const CType& type, CBinaryTypeLayout& shape,
                                   TextLayoutEvidence evidence) {
    // The ordinary description has already checked child types and depth.
    auto nested = [&](std::size_t index, const CType* type_ptr) {
        extend_text_type_shape(*type_ptr, shape.m_children.at(index), evidence);
    };
    switch (type.kind()) {
    case TypeKind::ARRAY:
    case TypeKind::SEQUENCE:
    case TypeKind::OPTIONAL:
        nested(0, type.elementType());
        break;
    case TypeKind::VARIANT:
        for (std::size_t i = 0; i < type.alternativeCount(); ++i)
            nested(i, type.alternativeType(i));
        break;
    case TypeKind::ASSOCIATIVE:
        nested(0, type.keyType());
        nested(1, type.mappedType());
        break;
    case TypeKind::BITFIELD: {
        const auto members = type.bitfieldMembers();
        for (std::size_t i = 0; i < members.size(); ++i) {
            auto& member = shape.m_children.at(i);
            if (evidence == TextLayoutEvidence::SCALAR_AND_BITFIELD) {
                member.m_settings.emplace_back("text-name");
                member.m_settings.emplace_back(members[i].m_name.m_human);
            }
            extend_text_type_shape(*members[i].m_pType, member.m_children.at(0), evidence);
        }
        break;
    }
    case TypeKind::ENUMERATION: {
        auto choices = type.choices();
        std::sort(choices.begin(), choices.end(), [](const CName& a, const CName& b) {
            return a.m_programmatic < b.m_programmatic;
        });
        shape.m_settings.emplace_back("text-names-default");
        shape.m_settings.push_back(type.enumName(type.defaultValue()));
        for (const auto& choice : choices) {
            shape.m_settings.emplace_back(choice.m_programmatic);
            shape.m_settings.emplace_back(choice.m_human);
        }
        break;
    }
    default:
        if (shape.m_tag == "integer" || shape.m_tag == "float") {
            // A native storage width alone does not authorize a semantic cast.
            const bool described_bool =
                append_text_numeric_bounds<char>(type, shape) ||
                append_text_numeric_bounds<signed char>(type, shape) ||
                append_text_numeric_bounds<unsigned char>(type, shape) ||
                append_text_numeric_bounds<short>(type, shape) ||
                append_text_numeric_bounds<unsigned short>(type, shape) ||
                append_text_numeric_bounds<int>(type, shape) ||
                append_text_numeric_bounds<unsigned int>(type, shape) ||
                append_text_numeric_bounds<long>(type, shape) ||
                append_text_numeric_bounds<unsigned long>(type, shape) ||
                append_text_numeric_bounds<long long>(type, shape) ||
                append_text_numeric_bounds<unsigned long long>(type, shape) ||
                append_text_numeric_bounds<float>(type, shape) ||
                append_text_numeric_bounds<double>(type, shape);
            if (!described_bool)
                shape.m_settings.emplace_back("shape-only");
        }
        if (evidence == TextLayoutEvidence::SCALAR_AND_BITFIELD)
            append_text_scalar_metadata(type, shape);
        break;
    }
}

/** Operation-local parent-first inventory of selected reflected class layouts.
 * Text class/field spellings identify entries; type descriptions reuse the
 * existing semantic shape vocabulary (including programmatic reference names).
 * This is layout evidence, not a native binding or full CType declaration.
 */
class CTextClassLayouts {
    memory::Vector<CBinaryClassLayout> m_entries;
    memory::Map<std::string, std::size_t, std::less<>> m_indices;
    memory::Set<CClassReference, CClassReferenceLess> m_capturedClasses;
    const std::size_t m_maxDepth;
    const TextLayoutEvidence m_evidence;
    TextClassLayoutMismatchPolicy m_mismatchPolicy = TextClassLayoutMismatchPolicy::REQUIRE_MATCH;
    TextClassLayoutMismatchHandler m_mismatchHandler;
    // A host acceptance is specific to the compared effective layout, not a
    // wildcard waiver for later changes to the same class.
    memory::Map<CClassReference, std::pair<std::string, memory::Vector<CBinaryPropertyLayout>>,
                CClassReferenceLess>
        m_accepted;

    static std::string name(const CClassInfo& cls, const CContext& c) {
        return std::string(graph_class_name(cls, c).m_human);
    }
    memory::Vector<CBinaryPropertyLayout> ownFields(const CClassInfo& cls,
                                                    const CContext& c) const {
        const auto selected = fields(cls, c);
        const auto inherited = cls.parent() ? fields(*cls.parent(), c).size() : 0;
        if (selected.size() > c.limits().m_maxCollection)
            throw CLegacyException("Text class property count exceeded");
        memory::Vector<CBinaryPropertyLayout> result;
        const CBinaryConfiguration descriptions;
        for (std::size_t i = inherited; i < selected.size(); ++i) {
            const auto& type = selected[i].type();
            auto shape = binary_detail::describe(type, descriptions, c, m_maxDepth);
            if (m_evidence != TextLayoutEvidence::SHAPE)
                extend_text_type_shape(type, shape, m_evidence);
            result.push_back({std::string(selected[i].m_name), std::move(shape)});
        }
        return result;
    }
    void verifyEntry(const CClassInfo& cls, const CContext& c, const CBinaryClassLayout& entry) {
        const auto check_identity = [&] {
            if (name(cls, c) != entry.m_name || entry.m_name.empty() ||
                graph_class(entry.m_name, format<CText>(), c) != &cls)
                throw CLegacyException("invalid or ambiguous Text class layout identity");
        };
        check_identity();
        const std::string_view stored_parent =
            entry.m_parent ? std::string_view(m_entries[*entry.m_parent].m_name)
                           : std::string_view{};
        const auto selected_parent = [&] {
            return cls.parent() ? name(*cls.parent(), c) : std::string{};
        };
        auto parent = selected_parent();
        auto properties = ownFields(cls, c);
        const auto matches = [&] {
            return stored_parent == parent && entry.m_properties == properties;
        };
        if (matches())
            return;
        // Advisory layout evidence is allowed for unshimmed classes only.
        // A contradictory description cannot replace an installed shim.
        if (has_selected_profile(cls, c))
            throw CLegacyException("selected Text class profile mismatch: " + entry.m_name);
        if (m_mismatchPolicy == TextClassLayoutMismatchPolicy::ALLOW_MISMATCH)
            return;
        if (auto prior = m_accepted.find(&cls); prior != m_accepted.end() &&
                                                prior->second.first == parent &&
                                                prior->second.second == properties)
            return;
        if (m_mismatchHandler) {
            const auto action =
                m_mismatchHandler({cls, entry, stored_parent, parent, properties}, c);
            // A callback may choose a contextual shim, but cannot substitute
            // the identity which the reader has already resolved.
            check_identity();
            parent = selected_parent();
            properties = ownFields(cls, c);
            if ((action == TextClassLayoutMismatchAction::RECHECK ||
                 action == TextClassLayoutMismatchAction::ACCEPT) &&
                matches())
                return;
            if (action == TextClassLayoutMismatchAction::ACCEPT && !has_selected_profile(cls, c)) {
                m_accepted.insert_or_assign(
                    CClassReference(&cls),
                    std::make_pair(std::move(parent), std::move(properties)));
                return;
            }
        }
        throw CLegacyException("Text class layout mismatch: " + entry.m_name);
    }
    std::size_t visit(const CClassInfo& cls, const CContext& c, std::size_t depth,
                      bool capture_bool) {
        if (!depth)
            throw CLegacyException("Text class inheritance depth exceeded");
        const auto parent =
            cls.parent()
                ? std::optional<std::size_t>(visit(*cls.parent(), c, depth - 1, capture_bool))
                : std::nullopt;
        const auto class_name = name(cls, c);
        if (class_name.empty() || class_name.size() > c.limits().m_maxString ||
            graph_class(class_name, format<CText>(), c) != &cls)
            throw CLegacyException("invalid or ambiguous Text class layout identity");
        if (auto prior = m_indices.find(class_name); prior != m_indices.end()) {
            const auto& entry = m_entries[prior->second];
            if (capture_bool) {
                if (entry.m_parent != parent || entry.m_properties != ownFields(cls, c))
                    throw CLegacyException("Text class layout mismatch: " + class_name);
            } else
                verifyEntry(cls, c, entry);
            return prior->second;
        }
        if (!capture_bool)
            throw CLegacyException("missing Text class layout: " + class_name);
        auto properties = ownFields(cls, c);
        if (m_entries.size() >= c.limits().m_maxCollection)
            throw CLegacyException("Text class layout count exceeded");
        const auto index = m_entries.size();
        m_entries.push_back({class_name, parent, std::move(properties)});
        m_indices.emplace(class_name, index);
        m_capturedClasses.insert(CClassReference(&cls));
        return index;
    }

public:
    explicit CTextClassLayouts(const CContext& c, TextLayoutEvidence evidence)
        : m_maxDepth(c.limits().m_maxDepth), m_evidence(evidence) {}
    CTextClassLayouts(memory::Vector<CBinaryClassLayout> entries, const CContext& c,
                      TextLayoutEvidence evidence,
                      TextClassLayoutMismatchPolicy mismatch_policy =
                          TextClassLayoutMismatchPolicy::REQUIRE_MATCH,
                      TextClassLayoutMismatchHandler mismatch_handler = {})
        : m_entries(std::move(entries)), m_maxDepth(c.limits().m_maxDepth), m_evidence(evidence),
          m_mismatchPolicy(mismatch_policy), m_mismatchHandler(std::move(mismatch_handler)) {
        for (std::size_t i = 0; i < m_entries.size(); ++i)
            m_indices.emplace(m_entries[i].m_name, i);
    }
    const auto& entries() const noexcept {
        return m_entries;
    }
    bool captured(const CClassInfo& cls) const {
        return m_capturedClasses.contains(&cls);
    }
    /// Select only identities for portable declaration capture, without
    /// computing layout evidence which is not requested by the writer.
    void captureIdentity(const CObject& object, const CContext& c) {
        auto depth = m_maxDepth;
        for (auto* cls_ptr = &supplementaryClass(object); cls_ptr; cls_ptr = cls_ptr->parent()) {
            if (!depth)
                throw CLegacyException("Text class inheritance depth exceeded");
            --depth;
            if (!m_capturedClasses.contains(cls_ptr)) {
                if (m_capturedClasses.size() >= c.limits().m_maxCollection)
                    throw CLegacyException("Text class selection count exceeded");
                m_capturedClasses.insert(CClassReference(cls_ptr));
            }
        }
    }
    void capture(const CObject& object, const CContext& c) {
        if (object.genericData() && object.genericData()->m_unknownClassName)
            throw CLegacyException("unresolved class has no verified Text layout");
        (void)visit(object.GetClassInfo(), c, m_maxDepth, true);
    }
    void verify(const CClassInfo& cls, const CContext& c) {
        (void)visit(cls, c, m_maxDepth, false);
    }
    /// Verify available evidence for a selected class and its ancestry. Missing
    /// descriptions are not evidence of a mismatch; unused entries are not visited.
    void verifySupplementary(const CClassInfo& cls, const CContext& c, std::size_t depth) {
        if (!depth)
            throw CLegacyException("Text class inheritance depth exceeded");
        if (cls.parent())
            verifySupplementary(*cls.parent(), c, depth - 1);
        const auto class_name = name(cls, c);
        const auto prior = m_indices.find(class_name);
        if (prior == m_indices.end())
            return;
        verifyEntry(cls, c, m_entries[prior->second]);
    }
    /// A recovered object has a native base, not an authoritative layout of
    /// its unknown logical class. Do not describe the implementation placeholder.
    static const CClassInfo& supplementaryClass(const CObject& object) {
        if (const auto* data_ptr = object.genericData(); data_ptr && data_ptr->m_unknownClassName) {
            if (!data_ptr->m_unknownBase.get() ||
                !object.GetClassInfo().isA(*data_ptr->m_unknownBase.get()))
                throw CLegacyException("invalid recovered Text class base");
            return *data_ptr->m_unknownBase.get();
        }
        return object.GetClassInfo();
    }
    void captureSupplementary(const CObject& object, const CContext& c) {
        (void)visit(supplementaryClass(object), c, m_maxDepth, true);
    }
    void verifySupplementary(const CObject& object, const CContext& c) {
        verifySupplementary(supplementaryClass(object), c, m_maxDepth);
    }
    void verifySupplementary(const CClassInfo& cls, const CContext& c) {
        verifySupplementary(cls, c, m_maxDepth);
    }
    void verifyAll(const CContext& c) {
        for (const auto& entry : m_entries) {
            const auto* cls_ptr = graph_class(entry.m_name, format<CText>(), c);
            if (!cls_ptr)
                throw CLegacyException("unavailable Text class layout: " + entry.m_name);
            verify(*cls_ptr, c);
        }
    }
};
} // namespace lo6rs::serialization::detail
