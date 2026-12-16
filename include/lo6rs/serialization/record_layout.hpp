/** @file
 * @brief Bind ordered structural values to authoritative reflected properties.
 */
#pragma once
#include <lo6rs/detail/property_snapshot.hpp>
#include <lo6rs/detail/transaction_rollback.hpp>
#include <lo6rs/lists/positional_type.hpp>
#include <lo6rs/serialization/field_selection.hpp>
#include <lo6rs/serialization/inline_objects.hpp>
#include <lo6rs/serialization/record_binding.hpp>
#include <lo6rs/reflection/object_references.hpp>
#include <lo6rs/serialization/record_ownership.hpp>
#include <lo6rs/serialization/metadata_coverage.hpp>
#include <lo6rs/serialization/supplementary_metadata.hpp>
#include <lo6rs/serialization/text_dynamic_extension.hpp>
#include <lo6rs/serialization/text_class_name.hpp>
#include <lo6rs/stream/record_layout.hpp>
#include <lo6rs/stream/bit_record_values.hpp>
#include <lo6rs/stream/record_named_slots.hpp>

namespace lo6rs::serialization {
namespace detail {
// Restore append-only builder bookkeeping on any exit before publication.
// These vectors contain nothrow-destructible entries; shrinking never allocates.
// Unlike a catch/rethrow pair this also works for early result returns.
template <class Vector> class CRecordAppendCheckpoint {
    Vector& m_vector;
    std::size_t m_size;
    bool m_bCommitted = false;

public:
    explicit CRecordAppendCheckpoint(Vector& vector) noexcept
        : m_vector(vector), m_size(vector.size()) {
        static_assert(std::is_nothrow_destructible_v<typename Vector::value_type>);
    }
    CRecordAppendCheckpoint(const CRecordAppendCheckpoint&) = delete;
    CRecordAppendCheckpoint& operator=(const CRecordAppendCheckpoint&) = delete;
    ~CRecordAppendCheckpoint() noexcept {
        if (!m_bCommitted)
            while (m_vector.size() > m_size)
                m_vector.pop_back();
    }
    void commit() noexcept {
        m_bCommitted = true;
    }
};
// All embedded value bindings require the same native construction/copy contract.
// Owning factory bodies deliberately do not require a copyable concrete object.
template <class T>
concept RecordInlineObject = std::derived_from<T, CObject> && std::default_initializable<T> &&
                             std::copy_constructible<T> && std::is_copy_assignable_v<T>;
template <class A, class T>
concept RecordInlineAllocator =
    std::default_initializable<A> &&
    (std::allocator_traits<A>::is_always_equal::value || memory::is_pmr_allocator<A, T>);

// Published native/global descriptors are permanent; contextual definitions
// must be retained by every prepared binding that borrows their properties.
[[nodiscard]] inline CResult<CClassReference> tryRetainSerializationClass(const CClassInfo& cls) {
    CCallStackDebugContext ctx;
    if (!cls.isPublished() || cls.inspectionOnly() || cls.recoveryOnly())
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION, "serialization layout requires an authoritative published class"));
    auto owner_ptr = cls.contextOwner();
    const auto& registered = class_registry();
    if (!owner_ptr && std::find(registered.begin(), registered.end(), &cls) == registered.end())
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION, "serialization layout requires an owned class definition"));
    return CClassReference(&cls);
}
#if LO6RS_HAS_EXCEPTIONS
inline CClassReference retain_serialization_class(const CClassInfo& cls) {
    return legacy_result_value(tryRetainSerializationClass(cls));
}
#endif
// Fixed arrays do not propagate allocators to their elements. Construct the
// staging elements with the same provider as an ordinary reflected value.
template <class T> struct CRecordInitial {
    static T make() {
        if constexpr (memory::is_pmr_value<T>)
            return T(memory::resource());
        else
            return T{};
    }
};
template <class T, std::size_t N> struct CRecordInitial<std::array<T, N>> {
    template <std::size_t... I> static std::array<T, N> makeElements(std::index_sequence<I...>) {
        return {{(static_cast<void>(I), CRecordInitial<T>::make())...}};
    }
    static std::array<T, N> make() {
        return makeElements(std::make_index_sequence<N>{});
    }
};
// Parallel properties are ordinary semantic vectors, while the physical slot
// count includes holes. Conversion is private to the staged record operation.
template <class T>
CResult<CNamedRecordSlots<std::shared_ptr<T>>>
pack_named_shared_slots_impl(const std::vector<std::string>& names,
                        const std::vector<std::shared_ptr<T>>& objects, const CContext& c,
                             CCallStackDebugContext& ctx) {
    if (names.size() != objects.size() || objects.size() > c.limits().m_maxCollection)
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION, "named owning slot extent mismatch or limit exceeded"));
    CNamedRecordSlots<std::shared_ptr<T>> slots;
    slots.reserve(objects.size());
    for (std::size_t i = 0; i < objects.size(); ++i) {
        if (names[i].size() > c.limits().m_maxString)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION, "named owning slot name exceeds limit"));
        if (objects[i])
            slots.emplace_back(CNamedRecordItem<std::shared_ptr<T>>{names[i], objects[i]});
        else if (names[i].empty())
            slots.emplace_back(std::nullopt);
        else
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION, "absent named owning slot has a name"));
    }
    return slots;
}
template <class T>
CResult<std::monostate> unpack_named_shared_slots_impl(CNamedRecordSlots<std::shared_ptr<T>>& slots,
                               std::vector<std::string>& names,
                               std::vector<std::shared_ptr<T>>& objects, const CContext& c,
                                    CCallStackDebugContext& ctx) {
    if (slots.size() > c.limits().m_maxCollection)
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION, "named owning slot count exceeds limit"));
    for (const auto& slot : slots)
        if (slot && (!slot->m_value || slot->m_name.size() > c.limits().m_maxString))
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION, "present named owning slot has an invalid name or null body"));
    // Validate the complete sequence before moving any body or modifying outputs.
    for (auto& slot : slots) {
        names.push_back(slot ? std::move(slot->m_name) : std::string{});
        objects.push_back(slot ? std::move(slot->m_value) : nullptr);
    }
    return std::monostate{};
}
#if LO6RS_HAS_EXCEPTIONS
template <class T>
CNamedRecordSlots<std::shared_ptr<T>>
pack_named_shared_slots(const std::vector<std::string>& names,
                        const std::vector<std::shared_ptr<T>>& objects, const CContext& c) {
    CCallStackDebugContext ctx;
    return legacy_result_value(pack_named_shared_slots_impl(names, objects, c, ctx));
}
template <class T>
void unpack_named_shared_slots(CNamedRecordSlots<std::shared_ptr<T>>& slots,
                               std::vector<std::string>& names,
                               std::vector<std::shared_ptr<T>>& objects, const CContext& c) {
    CCallStackDebugContext ctx;
    (void)legacy_result_value(unpack_named_shared_slots_impl(slots, names, objects, c, ctx));
}
#endif
} // namespace detail

/// Ordered structural layout for one exact reflected class. Build the physical
/// fields in order, then prepare an immutable snapshot or execute directly.
/// Supports value properties, explicit embedded bodies and qualified owning fields.
/// Bind every property once, or every element of a supported fixed array once.
/// Decode into private storage, validate every value and extent, then publish
/// through the existing property assignment/restore contracts.
class CReflectedRecordLayout {
    struct CRecord {
        const CObject* m_pSource = nullptr;
        memory::UnorderedMap<const CProperty*, memory::any> m_values;
        CDynamicPropertyBag m_dynamic{};
    };

    // Keep the effective names and profile identities independent of mutable
    // application options. A frozen asset context retains its immutable profiles.
    struct CFieldSelection {
        CContext m_context;
        struct CField {
            std::string m_name;
            const CProperty* m_pProperty;
        };
        memory::Vector<CField> m_fields;

        CResult<const CProperty*> propertyImpl(std::string_view name,
                                                CCallStackDebugContext& ctx) const {
            for (const auto& field : m_fields)
                if (field.m_name == name)
                    return field.m_pProperty;
            LO6RS_FAIL(ctx, CError(ErrorCode::UNKNOWN_PROPERTY,
                                   "property is absent from the selected record definition"));
        }
        const CProperty& property(std::string_view name) const {
            CCallStackDebugContext ctx;
            return *detail::legacy_result_value(propertyImpl(name, ctx));
        }
    };
    static CResult<const CProperty*> resolvePropertyImpl(
        const CClassInfo& cls, const CFieldSelection* selection_ptr,
        std::string_view name, CCallStackDebugContext& ctx) {
        return selection_ptr ? selection_ptr->propertyImpl(name, ctx) : cls.propertyImpl(name, ctx);
    }
    static const CProperty& resolveProperty(const CClassInfo& cls,
                                            const CFieldSelection* selection_ptr,
                                            std::string_view name) {
        return selection_ptr ? selection_ptr->property(name) : cls.property(name);
    }

public:
    /// Borrowed read-only view of the complete source or privately decoded record.
    /// Valid only during a derivation or validation callback; do not retain it.
    class CValues {
        const CClassInfo& m_class;
        const CRecord& m_record;
        const CFieldSelection* m_pSelection;
        friend class CReflectedRecordLayout;
        CValues(const CClassInfo& cls, const CRecord& record, const CFieldSelection* selection_ptr)
            : m_class(cls), m_record(record), m_pSelection(selection_ptr) {}

    public:
        /// Borrow a typed dependency; missing, mismatched or not-yet-decoded fields
        /// report errors rather than accessing an absent or incorrectly typed value.
        template <class T> CResult<const T*> getImpl(std::string_view name,
                                                    CCallStackDebugContext& ctx) const {
            auto selected = resolvePropertyImpl(m_class, m_pSelection, name, ctx);
            if (selected.encounteredError())
                return CResult<const T*>::propagateFailure(selected);
            const auto& property = *selected.value();
            if (property.type().nativeType() != ilcpl::type_id<std::remove_cvref_t<T>>())
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE,
                                       "reflected record value type mismatch"));
            if (m_record.m_pSource) {
                auto storage = property.addressImpl(*m_record.m_pSource, ctx);
                if (storage.encounteredError())
                    return CResult<const T*>::propagateFailure(storage);
                return static_cast<const T*>(storage.value());
            }
            const auto found = m_record.m_values.find(&property);
            if (found == m_record.m_values.end())
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE,
                                       "reflected record dependency has not been decoded"));
            if (const auto* ptr = memory::any_cast<T>(&found->second))
                return ptr;
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE,
                                   "reflected record staged value type mismatch"));
        }
        template <class T> const T& get(std::string_view name) const {
            CCallStackDebugContext ctx;
            return *detail::legacy_result_value(getImpl<T>(name, ctx));
        }
    };

    // Construction and immutable preparation.
    explicit CReflectedRecordLayout(const CClassInfo& cls);
    /// Prepare direct structural fields against an explicitly selected shim.
    /// Binding names are the effective serialized field names. The same
    /// selected definitions must be supplied at execution; no native fallback.
    /// Contextual bindings require direct, unmanaged properties; explicit native
    /// shared-owning bindings are also supported for byte-oriented bodies.
    CReflectedRecordLayout(const CClassInfo& cls, const CContext& context);
    /// Construct a native layout without spelling out GetStaticClassInfo().
    template <class T>
        requires std::derived_from<T, CObject>
    static CReflectedRecordLayout forClass() {
        return CReflectedRecordLayout(T::GetStaticClassInfo());
    }
    /// Construct a layout using the selected effective fields, never native fallback.
    static CReflectedRecordLayout forContextualClass(const CClassInfo& cls,
                                                     const CContext& context) {
        return CReflectedRecordLayout(cls, context);
    }
    template <class T>
        requires std::derived_from<T, CObject>
    static CReflectedRecordLayout forContextualClass(const CContext& context) {
        return forContextualClass(T::GetStaticClassInfo(), context);
    }
    /// Validate completeness and snapshot the builder, retaining descriptor ownership.
    std::shared_ptr<const CReflectedRecordLayout> prepare() const;
    const CClassInfo& targetClass() const noexcept {
        return *m_class.get();
    }
    /// Preflight the class and profile selection without constructing an object
    /// or reading bytes. Execution repeats this check on its actual options.
    [[nodiscard]] CResult<std::monostate> tryValidateEffectiveDefinition(const CContext& c) const;
    void requireEffectiveDefinition(const CContext& c) const;
    /// Physical shape of this prepared standalone body, when all serialized
    /// steps have stable Binary descriptions. Includes nested body structure.
    std::optional<CBinaryTypeLayout> binaryDescription() const;
    /// The primary fixed fields alone cannot represent additional properties.
    /// An installed extension contributes its own metadata coverage.
    constexpr CObjectMetadataCoverage metadataCoverage() const noexcept {
        return m_bTextDynamicExtension ? CTextDynamicExtension::metadataCoverage()
                                       : CObjectMetadataCoverage::fixedFields();
    }
    bool textFramed() const noexcept {
        return m_bTextBody;
    }

    // Physical body framing.
    /// Frame the physical fields as a fixed-cardinality sequence in F.
    /// Use checkValues() for non-serialized semantic invariants.
    template <class F> CReflectedRecordLayout& sequenceFields();
    /// Compose a punctuation-delimited native Text body, independent of class identity.
    CReflectedRecordLayout& textDelimitedFields(char open, char close, char separator);
    /// Preserve typed dynamic properties in an optional suffix following a
    /// complete framed native Text body. Absence represents an empty property bag.
    /// Other grammars must supply a separately qualified metadata mechanism.
    CReflectedRecordLayout&
    textDynamicExtension(TextDynamicValueSyntax syntax = TextDynamicValueSyntax::TAG_THEN_VALUE);

    // Value properties and split arrays.
    /// Bind a supported value by its programmatic property name, not offset or label.
    template <class T>
        requires(detail::CRecordBinding<T>::SUPPORTED)
    CReflectedRecordLayout& value(std::string_view name, CStreamRecordValue<T> codec);
    /// Register a scalar/value binding without throwing on invalid declarations.
    template <class T>
        requires(detail::CRecordBinding<T>::SUPPORTED)
    [[nodiscard]] CResult<std::monostate> tryValue(std::string_view name,
                                                 CStreamRecordValue<T> codec);
    /// Bind one element of a fixed native array at this physical position.
    /// All elements must be bound exactly once, and the whole property is
    /// validated and assigned once after decoding the complete record.
    template <class T, std::size_t N>
        requires(detail::CRecordBinding<std::array<T, N>>::SUPPORTED)
    CReflectedRecordLayout& arrayElement(std::string_view name, std::size_t index,
                                         CStreamRecordValue<T> codec);
    template <class T, std::size_t N>
        requires(detail::CRecordBinding<std::array<T, N>>::SUPPORTED)
    [[nodiscard]] CResult<std::monostate> tryArrayElement(std::string_view name, std::size_t index,
                                                        CStreamRecordValue<T> codec);
    /// Split array binding with an instance-dependent codec chosen from earlier locals.
    template <class T, std::size_t N, class... Local, class Factory>
        requires(sizeof...(Local) > 0 && detail::CRecordBinding<std::array<T, N>>::SUPPORTED)
    CReflectedRecordLayout& arrayElementFrom(std::string_view name, std::size_t index,
                                             std::tuple<CStreamRecordLocal<Local>...> keys,
                                             Factory factory);

    /// Bind several value-only properties to one explicitly byte-ended bit
    /// group. No padding between bit fields; aligned byte values opt in.
    template <class... Field>
        requires((detail::CRecordBinding<typename Field::Value>::SUPPORTED && ...) &&
                 sizeof...(Field) > 0)
    CReflectedRecordLayout& bitFields(StreamBitOrder order, StreamPaddingBit final_padding,
                                      Field... fields);

    // Embedded objects and collections.
    /// Embed a prepared exact native class body, not an independent document.
    /// The child layout itself must bind every property and may not bind references.
    template <class T>
        requires detail::RecordInlineObject<T>
    CReflectedRecordLayout& inlineObject(std::string_view name,
                                         const CReflectedRecordLayout& child);
    /// Apply an optional exact class name in the enclosing Text value context.
    /// The embedded object already has a definite native type; no factory is used.
    template <class T>
        requires detail::RecordInlineObject<T>
    CReflectedRecordLayout& inlineTextObject(std::string_view name,
                                             const CReflectedRecordLayout& child,
                                             CTextKnownClassName identity = {});
    /// Embed a counted or marker-delimited sequence of exact native class bodies.
    template <class T, class A = std::allocator<T>>
        requires detail::RecordInlineObject<T> && detail::RecordInlineAllocator<A, T>
    CReflectedRecordLayout&
    inlineObjects(std::string_view name, std::shared_ptr<const CStreamCollectionCodec> boundary_ptr,
                  const CReflectedRecordLayout& child);
    /// Embed a native vector of definite-type Text objects. The collection
    /// grammar supplies its boundaries; each element independently accepts an
    /// omitted or matching class name. Native list adapters remain separate.
    template <class T, class A = std::allocator<T>>
        requires detail::RecordInlineObject<T> && detail::RecordInlineAllocator<A, T>
    CReflectedRecordLayout&
    inlineTextObjects(std::string_view name,
                      std::shared_ptr<const CStreamCollectionCodec> boundary_ptr,
                      const CReflectedRecordLayout& child, CTextKnownClassName identity = {});
    /// Embed a positional value list of exact native class bodies. The list's
    /// semantic element descriptor must be the ordinary exact object descriptor.
    template <class T>
        requires detail::RecordInlineObject<T>
    CReflectedRecordLayout& inlineList(std::string_view name,
                                       std::shared_ptr<const CStreamCollectionCodec> boundary_ptr,
                                       const CReflectedRecordLayout& child);
    /// Text list field with optional exact class names for each embedded value.
    template <class T>
        requires detail::RecordInlineObject<T>
    CReflectedRecordLayout&
    inlineTextList(std::string_view name,
                   std::shared_ptr<const CStreamCollectionCodec> boundary_ptr,
                   const CReflectedRecordLayout& child, CTextKnownClassName identity = {});
    /// A single native Text collection is the entire primary body, without
    /// another field envelope. It can be followed by the metadata suffix.
    /// Do not add physical fields or framing before or after this binding.
    template <class T>
        requires detail::RecordInlineObject<T>
    CReflectedRecordLayout&
    textListBody(std::string_view name, const CReflectedRecordLayout& child,
                 CTextKnownClassName identity = {},
                 TextCollectionLayout layout = TextCollectionLayout::INDENTED);

    // Owning object definitions (not graph references).
    /// Bind a shared-owning native property to a trusted private factory codec.
    /// A shared body is a tree definition, never an identity reference.
    template <class T>
        requires std::derived_from<T, CObject>
    CReflectedRecordLayout& sharedObject(std::string_view name,
                                         CStreamRecordValue<std::shared_ptr<T>> codec);
    /// Bind an ordered native vector of shared-owning object values. The caller
    /// supplies its framing and nullable/polymorphic element representation.
    template <class T, class A>
        requires std::derived_from<T, CObject>
    CReflectedRecordLayout&
    sharedObjects(std::string_view name,
                  CStreamRecordValue<std::vector<std::shared_ptr<T>, A>> codec);
    /// Interleave two direct native vector properties as named owning slots.
    /// Both vectors have the same extent; an absent object requires an empty
    /// name. A present slot must decode a nonnull object. Names are not class
    /// discriminators. The selected codec controls presence, naming and count.
    template <class T>
        requires std::derived_from<T, CObject>
    CReflectedRecordLayout&
    namedSharedObjects(std::string_view names, std::string_view objects,
                       CStreamRecordValue<CNamedRecordSlots<std::shared_ptr<T>>> codec);

    // Derived fields, dependent codecs and validation.
    /// Read temporary metadata or derive it from the complete source on write.
    /// The derivation receives a borrowed typed view, not a mutable CObject.
    template <class T, class Derive>
    CReflectedRecordLayout& local(std::string name, CStreamRecordLocal<T> key,
                                  CStreamRecordValue<T> codec, Derive derive);
    /// Bind a semantic field and publish its value as an earlier local for
    /// later representation selection without a second physical encoding.
    template <class T>
        requires(detail::CRecordBinding<T>::SUPPORTED && std::copy_constructible<T>)
    CReflectedRecordLayout& valueAsLocal(std::string_view name, CStreamRecordLocal<T> key,
                                         CStreamRecordValue<T> codec);
    /// Select a reflected property's representation using a declared earlier local.
    template <class Local, class Factory,
              class T = typename std::invoke_result_t<const Factory&, const Local&>::Value>
        requires(detail::CRecordBinding<T>::SUPPORTED)
    CReflectedRecordLayout& valueFrom(std::string_view name, CStreamRecordLocal<Local> key,
                                      Factory factory);
    /// Select a representation from multiple typed, previously declared locals.
    template <class... Local, class Factory,
              class T = typename std::invoke_result_t<const Factory&, const Local&...>::Value>
        requires(sizeof...(Local) > 0 && detail::CRecordBinding<T>::SUPPORTED)
    CReflectedRecordLayout& valueFrom(std::string_view name,
                                      std::tuple<CStreamRecordLocal<Local>...> keys,
                                      Factory factory);
    /// Add a complete-record invariant. Throw to reject the semantic values.
    /// Runs before encoding, before any read setter, and after assignment to
    /// verify that managed setters did not violate the invariant.
    CReflectedRecordLayout& checkValues(std::function<void(const CValues&)> check);
    /// Install a checked invariant; execution preserves the supplied error and
    /// rolls back any already published values before returning the failure.
    using ValueCheck = std::function<CResult<std::monostate>(const CValues&,
                                                            CCallStackDebugContext&)>;
    [[nodiscard]] CResult<std::monostate> tryCheckValues(ValueCheck check);
    /// A physical marker has no corresponding semantic property.
    template <std::integral T>
    CReflectedRecordLayout& constant(std::string name, T expected,
                                     std::shared_ptr<const CStreamIntegerCodec> codec_ptr);

    // Reuse this body inside another structural layout.
    /// Snapshot the layout as a consecutive inline body. It uses the enclosing
    /// bounded operation and consumes one depth level. Read targets must be private
    /// staging storage; the containing record controls final publication.
    template <class T>
        requires detail::RecordInlineObject<T>
    CStreamRecordValue<T> asValue() const;
    /// Reusable exact-type Text envelope as a bounded consecutive value.
    /// This does not participate in graph identity or factory construction.
    template <class T>
        requires detail::RecordInlineObject<T>
    CStreamRecordValue<T> asTextValue(CTextKnownClassName identity = {}) const;
    /// Construct one exact class in private unique ownership from a consecutive
    /// body. The enclosing record owns publication, byte limits and any asset
    /// transaction. No class name or graph identity is read or written here.
    /// Contextual plans retain their selected direct-field definition.
    CStreamRecordValue<std::unique_ptr<CObject>> asUniqueValue() const;
    /// Construct an exact concrete reflected class under fresh shared ownership.
    /// T is the declared native base; no discriminator is inserted. Compose a
    /// nullable marker or explicit class selector separately when required.
    template <class T>
        requires std::derived_from<T, CObject>
    CStreamRecordValue<std::shared_ptr<T>> asSharedValue() const;

    // Execute a direct or supplemented operation.
    /// Stage the complete standalone body; return bytes only on success.
    [[nodiscard]] CResult<std::string> tryEncodeObject(const CObject& object,
                                                       const CContext& c = {}) const;
    std::string encodeObject(const CObject& object, const CContext& c = {}) const;
    /// Read exactly the supplied byte extent, leaving following bytes untouched.
    /// On failure registered state is restored; arbitrary setter side effects
    /// and consumed input cannot be rolled back.
    void readObject(std::istream& in, std::size_t size, CObject& object,
                    const CContext& c = {}) const;
    /// Prepare both extents without mutating the source. The explicitly chosen
    /// carrier grammar is independent of the primary record's field codecs.
    template <class F>
        requires(std::same_as<F, CBinary> || std::same_as<F, CWire>)
    CSupplementedRecord encodeSupplemented(const CObject& object, const CContext& c = {}) const;
    /// Reconstruct both bounded extents into private values before publishing.
    /// A complete empty inventory replaces rather than retains prior metadata.
    template <class F>
        requires(std::same_as<F, CBinary> || std::same_as<F, CWire>)
    void readSupplemented(std::istream& in, std::size_t size, std::istream& supplementary,
                          std::size_t supplementary_size, CObject& object,
                          const CContext& c = {}) const;

    // Enclosing Text grammar integration (advanced; normally used by dispatch).
    /// Stage a framed Text body using the enclosing indentation before writing
    /// it. The caller owns the enclosing delimiter and transport budget.
    void writeTextPrefix(std::ostream& out, const CObject& object, const CContext& c = {}) const;
    /// Read one complete framed Text body, leaving the enclosing separator
    /// untouched. The caller may validate its boundary before publication.
    /// No format inference, factory dispatch, or identity services are installed.
    void readTextPrefix(std::istream& in, CObject& object, const CContext& c = {},
                        const std::function<void()>& check_end = {},
                        const std::function<void()>& finalize = {}) const;

private:
    template <class T> struct CAccess {
        const CProperty* m_pProperty;
        T& operator()(CRecord& record) const {
            auto entry = record.m_values.find(m_pProperty);
            if (entry == record.m_values.end())
                entry =
                    record.m_values.emplace(m_pProperty, detail::CRecordInitial<T>::make()).first;
            return memory::any_cast<T&>(entry->second);
        }
        const T& operator()(const CRecord& record) const {
            return m_pProperty->get<T>(*record.m_pSource);
        }
    };
    template <class T, std::size_t N> struct CArrayAccess {
        CAccess<std::array<T, N>> m_access;
        std::size_t m_index;
        T& operator()(CRecord& record) const {
            return m_access(record).at(m_index);
        }
        const T& operator()(const CRecord& record) const {
            return m_access(record).at(m_index);
        }
    };
    struct CArrayBinding {
        const CProperty* m_pProperty;
        memory::Vector<std::uint8_t> m_bound;
    };
    CClassReference m_class;
    std::shared_ptr<const CFieldSelection> m_pSelection;
    CStreamRecordLayout<CRecord> m_layout;
    memory::Vector<const CProperty*> m_properties;
    memory::Vector<const CProperty*> m_ownedProperties;
    memory::Vector<CArrayBinding> m_arrayBindings;
    memory::Vector<std::variant<std::function<void(const CValues&)>, ValueCheck>> m_checks;
    using InlineCheck = std::function<void(const CObject&, const CContext&, bool)>;
    memory::Vector<InlineCheck> m_inlineChecks;
    using CPath = detail::SupplementaryPath;
    using CInventory = detail::CSupplementaryInventory;
    struct CSupplementaryBinding {
        std::function<void(const CObject&, CPath&, CInventory&, const CContext&)> m_collect;
        std::function<void(CRecord*, CObject*, CPath&, CInventory&)> m_apply;
    };
    memory::Vector<CSupplementaryBinding> m_supplementaryBindings;

    // The primary codecs remain unmodified. Only nested structural records
    // participating in this prepared operation may omit their typed bags.
    class CSupplementaryScope {
        CContext m_context;

    public:
        explicit CSupplementaryScope(const CContext& c) : m_context(c) {
            m_context.m_recordSupplementaryState.m_pActive = memory::make_shared<bool>(true);
        }
        ~CSupplementaryScope() {
            *m_context.m_recordSupplementaryState.m_pActive = false;
        }
        CSupplementaryScope(const CSupplementaryScope&) = delete;
        CSupplementaryScope& operator=(const CSupplementaryScope&) = delete;
        const CContext& options() const noexcept {
            return m_context;
        }
    };
    static bool supplementaryActive(const CContext& c) noexcept {
        const auto& active_ptr = c.m_recordSupplementaryState.m_pActive;
        return active_ptr && *active_ptr;
    }
    static CResult<std::monostate> ordinaryEntryImpl(const CContext& c,
                                                      CCallStackDebugContext& ctx) {
        if (c.m_recordSupplementaryState.m_pActive)
            LO6RS_FAIL(ctx, CError("supplementary metadata context is private to its record operation"));
        return std::monostate{};
    }
    static void requireOrdinaryEntry(const CContext& c) {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(ordinaryEntryImpl(c, ctx));
    }
    void requireSupplementaryOptions(const CContext& c) const {
        requireOrdinaryEntry(c);
        if (!binaryDescription() || c.knowledge().m_pAssetContext ||
            !c.knowledge().m_profiles.empty() || c.hasTraversalServices() ||
            c.hasIdentityBindings() || c.hasRepresentationServices() ||
            detail::context_execution(c).m_pBinaryInlineBodies ||
            detail::context_execution(c).m_pTextClassBodies ||
            detail::context_execution(c).m_bStructuralTextDocumentBody ||
            detail::context_execution(c).m_observeStructuralEmbedded ||
            detail::context_execution(c).m_observeObjectLayout)
            throw CLegacyException(
                "supplementary metadata requires an independent described native record");
    }
    template <class T, class Visit> static void visitSupplementaryValues(T& value, Visit visit) {
        using Value = std::remove_cv_t<T>;
        if constexpr (std::derived_from<Value, CObject>) {
            visit(value, std::nullopt);
        } else {
            for (std::size_t i = 0; i < value.size(); ++i) {
                if constexpr (std::derived_from<Value, CVirtualList>)
                    visit(value.at(static_cast<std::int32_t>(i)), i);
                else
                    visit(value.at(i), i);
            }
        }
    }
    template <class T>
    static CSupplementaryBinding
    supplementaryBinding(const CProperty* property_ptr,
                         std::shared_ptr<const CReflectedRecordLayout> child_ptr) {
        const std::string name(property_ptr->name().m_programmatic);
        return {[property_ptr, child_ptr, name](const CObject& object, CPath& path,
                                                CInventory& inventory, const CContext& c) {
                    visitSupplementaryValues(
                        property_ptr->get<T>(object), [&](const CObject& value, auto index) {
                            path.push_back({name, index});
                            child_ptr->collectSupplementary(value, path, inventory, c);
                            path.pop_back();
                        });
                },
                [property_ptr, child_ptr, name](CRecord* record_ptr, CObject* object_ptr,
                                                CPath& path, CInventory& inventory) {
                    auto& values = record_ptr
                                       ? memory::any_cast<T&>(record_ptr->m_values.at(property_ptr))
                                       : *static_cast<T*>(property_ptr->address(*object_ptr));
                    visitSupplementaryValues(values, [&](CObject& value, auto index) {
                        path.push_back({name, index});
                        child_ptr->applySupplementary(value, path, inventory);
                        path.pop_back();
                    });
                }};
    }
    void collectSupplementary(const CObject& object, CPath& path, CInventory& inventory,
                              const CContext& c) const {
        inventory.collect(path, object, c);
        for (const auto& binding : m_supplementaryBindings)
            binding.m_collect(object, path, inventory, c);
    }
    void applySupplementary(CObject& object, CPath& path, CInventory& inventory) const {
        if (!object.dynamicProperties().empty())
            throw CLegacyException("primary structural body already contains dynamic metadata");
        object.setDynamicProperties(inventory.take(path, *m_class.get()));
        for (const auto& binding : m_supplementaryBindings)
            binding.m_apply(nullptr, &object, path, inventory);
    }
    bool m_bTextBody = false;
    bool m_bPackedFields = false;
    bool m_bWholeTextList = false;
    bool m_bTextDynamicExtension = false;

    CResult<std::monostate> additionalFieldsImpl(CCallStackDebugContext& ctx) const {
        if (m_bWholeTextList)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
                                   "a complete Text list body cannot acquire additional physical fields or framing"));
        return std::monostate{};
    }
    void requireAdditionalFields() const {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(additionalFieldsImpl(ctx));
    }
    const CProperty& resolveProperty(std::string_view name) const {
        return resolveProperty(*m_class.get(), m_pSelection.get(), name);
    }
    std::size_t requiredPropertyCount() const {
        return m_pSelection ? m_pSelection->m_fields.size() : m_class.get()->properties().size();
    }
    void requireNativePlan() const {
        if (m_pSelection)
            throw CLegacyException("contextual structural records require direct field bindings");
    }
    template <class T, class Match, class Bind>
    CResult<std::monostate> bindImpl(std::string_view name, Match matches, Bind action,
                                    CCallStackDebugContext& ctx) {
        auto additional = additionalFieldsImpl(ctx);
        if (additional.encounteredError())
            return additional;
        auto selected = resolvePropertyImpl(*m_class.get(), m_pSelection.get(), name, ctx);
        if (selected.encounteredError())
            return CResult<std::monostate>::propagateFailure(selected);
        const auto& property = *selected.value();
        if (property.readOnly() || !matches(property.type()))
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE,
                                   "unsupported reflected record property binding"));
        if (std::find(m_properties.begin(), m_properties.end(), &property) != m_properties.end())
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
                                   "duplicate reflected record property binding"));
        detail::CRecordAppendCheckpoint checkpoint(m_properties);
        m_properties.push_back(&property);
        auto bound = action(CAccess<T>{&property});
        if (bound.encounteredError())
            return bound;
        checkpoint.commit();
        return std::monostate{};
    }
    template <class T, class Match, class Bind>
    CReflectedRecordLayout& bindChecked(std::string_view name, Match matches, Bind action) {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(bindImpl<T>(name, std::move(matches),
            [&](auto access) -> CResult<std::monostate> {
                action(access);
                return std::monostate{};
            }, ctx));
        return *this;
    }
    template <class T, class Bind>
    CReflectedRecordLayout& bind(std::string_view name, Bind action) {
        return bindChecked<T>(name, detail::CRecordBinding<T>::matches, std::move(action));
    }
    template <class T, std::size_t N, class Bind>
    CResult<std::monostate> bindArrayElementImpl(std::string_view name, std::size_t index,
                                                Bind action, CCallStackDebugContext& ctx) {
        auto additional = additionalFieldsImpl(ctx);
        if (additional.encounteredError())
            return additional;
        auto selected = resolvePropertyImpl(*m_class.get(), m_pSelection.get(), name, ctx);
        if (selected.encounteredError())
            return CResult<std::monostate>::propagateFailure(selected);
        const auto& property = *selected.value();
        if (index >= N || property.readOnly() ||
            !detail::CRecordBinding<std::array<T, N>>::matches(property.type()))
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION, "unsupported reflected record array element binding"));
        auto group =
            std::find_if(m_arrayBindings.begin(), m_arrayBindings.end(),
                         [&](const auto& binding) { return binding.m_pProperty == &property; });
        auto access = CArrayAccess<T, N>{{&property}, index};
        if (group != m_arrayBindings.end()) {
            if (group->m_bound.at(index))
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION, "duplicate reflected record array element binding"));
            auto bound = action(access);
            if (bound.encounteredError())
                return bound;
            group->m_bound[index] = 1;
            return std::monostate{};
        }
        if (std::find(m_properties.begin(), m_properties.end(), &property) != m_properties.end())
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION, "reflected record array already bound as a whole"));
        detail::CRecordAppendCheckpoint property_checkpoint(m_properties);
        detail::CRecordAppendCheckpoint array_checkpoint(m_arrayBindings);
        m_properties.push_back(&property);
        m_arrayBindings.push_back({&property, memory::Vector<std::uint8_t>(N, 0)});
        auto bound = action(access);
        if (bound.encounteredError())
            return bound;
        m_arrayBindings.back().m_bound[index] = 1;
        array_checkpoint.commit();
        property_checkpoint.commit();
        return std::monostate{};
    }
    template <class T, std::size_t N, class Bind>
    CReflectedRecordLayout& bindArrayElement(std::string_view name, std::size_t index,
                                           Bind action) {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(bindArrayElementImpl<T, N>(name, index,
            [&](auto access) -> CResult<std::monostate> {
                action(access);
                return std::monostate{};
            }, ctx));
        return *this;
    }
    static std::string arrayFieldName(std::string_view name, std::size_t index) {
        return std::string(name) + "[" + std::to_string(index) + "]";
    }
    template <class T> static bool inlineTypeMatches(const CType& type) {
        return type.nativeType() == ilcpl::type_id<std::remove_cvref_t<T>>() &&
               type.kind() == TypeKind::OBJECT &&
               type.objectReferenceKind() == ObjectReferenceKind::NONE &&
               !type.hasCapability<CListCapability>() &&
               type.referencedClass() == &T::GetStaticClassInfo();
    }
    // Inline bodies replace whole native values. Check the existing value tree
    // before reading so unknown metadata cannot be discarded by replacement.
    // Recheck nested layout invariants after outer managed setters have run.
    template <class T, class Match>
    CReflectedRecordLayout& bindInline(std::string_view name, const CReflectedRecordLayout& child,
                                       Match matches, CStreamRecordValue<T> codec) {
        requireNativePlan();
        const auto* property_ptr = &resolveProperty(name);
        auto child_ptr = child.prepare();
        detail::CRecordAppendCheckpoint inline_checkpoint(m_inlineChecks);
        detail::CRecordAppendCheckpoint supplementary_checkpoint(m_supplementaryBindings);
        m_inlineChecks.push_back([property_ptr, child_ptr](const CObject& object, const CContext& c,
                                                           bool check_values_bool) {
            auto visit = [&](const CObject& value) {
                const auto context = c.nested();
                if (check_values_bool) {
                    child_ptr->validateValues(CRecord{&value, {}});
                    child_ptr->checkInline(value, context, true);
                } else {
                    child_ptr->requireObject(value, context);
                }
            };
            const auto& value = property_ptr->get<T>(object);
            if constexpr (std::derived_from<T, CObject>)
                visit(value);
            else
                for (const auto& element : value)
                    visit(element);
        });
        m_supplementaryBindings.push_back(supplementaryBinding<T>(property_ptr, child_ptr));
        bindChecked<T>(name, std::move(matches), [&](auto access) {
            m_layout.value(std::string(name), access, std::move(codec));
        });
        supplementary_checkpoint.commit();
        inline_checkpoint.commit();
        return *this;
    }
    // The vector's semantic shape and native storage must agree regardless of
    // whether its elements have Text class-name envelopes.
    template <class T, class A>
    CReflectedRecordLayout&
    bindVector(std::string_view name, std::shared_ptr<const CStreamCollectionCodec> boundary_ptr,
               const CReflectedRecordLayout& child, CStreamRecordValue<T> element) {
        using Storage = std::vector<T, A>;
        auto codec = record_sequence<Storage>(std::move(boundary_ptr), std::move(element));
        return bindInline<Storage>(
            name, child,
            [](const CType& type) {
                const auto* element_ptr = type.elementType();
                return type.nativeType() == ilcpl::type_id<std::remove_cvref_t<Storage>>() &&
                       type.kind() == TypeKind::SEQUENCE && detail::record_unowned_type(type) &&
                       element_ptr && inlineTypeMatches<T>(*element_ptr);
            },
            std::move(codec));
    }
    template <class T>
    CReflectedRecordLayout&
    bindList(std::string_view name, std::shared_ptr<const CStreamCollectionCodec> boundary_ptr,
             const CReflectedRecordLayout& child, CStreamRecordValue<T> element) {
        using List = CVariableList<T>;
        using Storage = typename List::NativeStorage;
        auto element_ptr = object_type<T>();
        auto type_ptr = variable_list_type(element_ptr);
        auto sequence = record_sequence<Storage>(std::move(boundary_ptr), std::move(element));
        CStreamRecordValue<List> codec{
            [sequence, element_ptr](auto& in, List& list, const CContext& c) {
                auto bounded = c;
                bounded.limits().m_maxCollection =
                    std::min(c.limits().m_maxCollection, static_cast<std::size_t>(INT32_MAX));
                Storage values;
                sequence.read(in, values, bounded);
                list = List(element_ptr, std::move(values));
            },
            [sequence](auto& out, const List& list, const CContext& c) {
                sequence.write(out, list.values(), c);
            },
            sequence.binaryDescription()};
        return bindInline<List>(
            name, child, [type_ptr](const CType& type) { return type_ptr->equals(type); },
            std::move(codec));
    }
    void checkInline(const CObject& object, const CContext& c, bool check_values_bool) const {
        for (const auto& check : m_inlineChecks)
            check(object, c, check_values_bool);
    }
    CResult<std::monostate> validateValuesImpl(const CRecord& record,
                                              CCallStackDebugContext& ctx) const {
        const CValues values(*m_class.get(), record, m_pSelection.get());
        for (const auto& check : m_checks) {
            if (const auto* checked_ptr = std::get_if<ValueCheck>(&check)) {
                auto status = (*checked_ptr)(values, ctx);
                if (status.encounteredError())
                    return status;
            } else
                std::get<0>(check)(values); // Legacy callback compatibility.
        }
        return std::monostate{};
    }
    void validateValues(const CRecord& record) const {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(validateValuesImpl(record, ctx));
    }

    // Only direct property assignment is qualified for shared ownership. A
    // managed setter could mutate an old pointee through a shallow snapshot.
    void requireOwnedReplacement(const CObject& object, const CContext& c) const {
        if (m_ownedProperties.empty())
            return;
        memory::UnorderedSet<const CObject*> seen;
        seen.insert(&object);
        for (const auto* property_ptr : m_ownedProperties)
            detail::require_replaceable_record_value(property_ptr->type(),
                                                     property_ptr->address(object), c, seen);
    }
    template <class T, class Match>
    CReflectedRecordLayout& bindOwned(std::string_view name, Match matches,
                                      CStreamRecordValue<T> codec) {
        const auto* property_ptr = &resolveProperty(name);
        if (property_ptr->hasManagedSetter() || property_ptr->isRuntime())
            throw CLegacyException("owning record requires a direct native property");
        detail::CRecordAppendCheckpoint checkpoint(m_ownedProperties);
        m_ownedProperties.push_back(property_ptr);
        bindChecked<T>(name, std::move(matches), [&](auto access) {
            m_layout.value(std::string(name), access, std::move(codec));
        });
        checkpoint.commit();
        return *this;
    }
public:
    /// Check structural completeness without traversing an object or starting I/O.
    [[nodiscard]] CResult<std::monostate> tryValidateBindings() const {
        CCallStackDebugContext ctx;
        if (!m_ownedProperties.empty()) {
            if (textFramed())
                LO6RS_FAIL(ctx, CError("owning record fields require a byte-oriented body"));
            for (const auto* property_ptr : m_properties)
                if (property_ptr->hasManagedSetter() || property_ptr->isRuntime())
                    LO6RS_FAIL(ctx, CError("owning record requires direct native properties"));
        }
        if (m_properties.size() != requiredPropertyCount())
            LO6RS_FAIL(ctx, CError("reflected record must bind every property exactly once"));
        for (const auto& group : m_arrayBindings)
            if (std::find(group.m_bound.begin(), group.m_bound.end(), 0) != group.m_bound.end())
                LO6RS_FAIL(ctx, CError("reflected record must bind every split array element exactly once"));
        return std::monostate{};
    }

    /// Validate direct-operation configuration and budgets before starting I/O.
    [[nodiscard]] CResult<std::monostate> tryValidateOperation(const CContext& c) const {
        CCallStackDebugContext ctx;
        if (detail::context_execution(c).m_pBinaryInlineBodies ||
            detail::context_execution(c).m_pTextClassBodies || c.hasTraversalServices() ||
            c.hasIdentityBindings() || detail::context_execution(c).m_observeObjectLayout ||
            detail::context_execution(c).m_pBinaryDocument ||
            detail::context_execution(c).m_pStreamValues ||
            detail::context_execution(c).m_pStreamCollections ||
            detail::context_execution(c).m_pStreamGraphEnvelope ||
            detail::context_execution(c).m_pStreamTextSyntax)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION, "reflected record requires a standalone direct operation"));
        if (!c.limits().m_maxDepth || m_properties.size() > c.limits().m_maxCollection)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION, "reflected record depth or field limit exceeded"));
        for (const auto& group : m_arrayBindings)
            if (group.m_bound.size() > c.limits().m_maxCollection)
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION, "reflected record array exceeds collection limit"));
        return std::monostate{};
    }

private:
    void requireComplete() const {
        (void)detail::legacy_result_value(tryValidateBindings());
    }
    CResult<std::monostate> requireObjectImpl(const CObject& object, const CContext& c,
                                              CCallStackDebugContext& ctx) const {
        if (auto valid = tryValidateBindings(); valid.encounteredError())
            return valid;
        if (&object.GetClassInfo() != m_class.get() || object.definitionObject())
            LO6RS_FAIL(ctx, CError("reflected record class mismatch"));
        if (auto valid = tryValidateEffectiveDefinition(c); valid.encounteredError())
            return valid;
        const auto coverage = supplementaryActive(c) && !textFramed()
                                  ? CObjectMetadataCoverage::reflectedFields(RetainedDataCoverage::NONE)
                                  : metadataCoverage();
        if (auto valid = coverage.validateSupportedImpl(object, ctx); valid.encounteredError())
            return valid;
        if (auto valid = tryValidateOperation(c); valid.encounteredError())
            return valid;
        checkInline(object, c, false);
        return std::monostate{};
    }
    void requireObject(const CObject& object, const CContext& c) const {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(requireObjectImpl(object, c, ctx));
    }
    // The caller owns transaction setup and the total byte-budget checks.
    CRecord readExactRecord(std::istream& in, std::size_t size, CContext& options) const {
        options.limits().m_maxGraphBytes = size;
        detail::CLimitedInput bounded(in.rdbuf(), size);
        std::istream source(&bounded);
        auto record = m_layout.readPrefix(source, options);
        if (!source || bounded.remaining())
            throw CLegacyException("reflected record extent mismatch");
        return record;
    }
    CResult<CRecord> sourceRecordImpl(const CObject& object, CCallStackDebugContext& ctx) const {
        for (auto property_ptr : m_properties) {
            if (property_ptr->supportsResultOperations()) {
                if (auto valid = property_ptr->validateImpl(object, ctx); valid.encounteredError())
                    return CResult<CRecord>::propagateFailure(valid);
            } else
                property_ptr->validate(object); // Legacy descriptor or property callback.
        }
        CRecord record{&object, {}};
        if (auto valid = validateValuesImpl(record, ctx); valid.encounteredError())
            return CResult<CRecord>::propagateFailure(valid);
        return record;
    }
    CRecord sourceRecord(const CObject& object) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(sourceRecordImpl(object, ctx));
    }
    // Native failures remain values until rollback completes. Legacy format
    // callbacks and unmigrated descriptors retain their existing contracts.
    CResult<std::monostate> publishImpl(CObject& object, const CRecord& record, const CContext& c,
                                        CCallStackDebugContext& ctx,
                                        const std::function<void()>& finalize) const {
        using Status = CResult<std::monostate>;
        CCallStackDebugContext::CFrame frame(ctx, {"publish reflected structural record"});
        for (auto property_ptr : m_properties) {
            const auto& value = record.m_values.at(property_ptr);
            if (property_ptr->supportsResultOperations()) {
                const auto valid = property_ptr->validateBoxedImpl(value, ctx);
                if (valid.encounteredError())
                    return valid;
            } else
                property_ptr->validateBoxed(value);
        }
        if (auto valid = validateValuesImpl(record, ctx); valid.encounteredError())
            return valid;
        memory::Vector<::lo6rs::detail::CPropertySnapshot> snapshots;
        const auto capture = [&](const CProperty& property) -> Status {
            if (property.supportsResultOperations()) {
                auto result =
                    ::lo6rs::detail::CPropertySnapshot::captureImpl(property, object, ctx);
                if (result.encounteredError())
                    return Status::propagateFailure(result);
                snapshots.push_back(::lo6rs::detail::take_fresh_success(std::move(result)));
            } else
                snapshots.push_back(::lo6rs::detail::CPropertySnapshot::capture(property, object));
            return std::monostate{};
        };
        // Contextual plans admit only direct bindings; omitted fields are not copied.
        if (m_pSelection) {
            for (auto property_ptr : m_properties) {
                const auto status = capture(*property_ptr);
                if (status.encounteredError())
                    return status;
            }
        } else {
            for (auto property_ptr : m_class.get()->properties()) {
                const auto status = capture(*property_ptr);
                if (status.encounteredError())
                    return status;
            }
        }
        auto previous_dynamic_ptr = object.copyDynamicData();
        auto previous_generic_ptr =
            object.genericData() ? std::make_unique<CGenericData>(*object.genericData()) : nullptr;
        const auto rollback = [&]() -> Status {
            LO6RS_DISABLE_EXCEPTIONS_IN_SCOPE(ctx);
            CCallStackDebugContext::CFrame rollback_frame(ctx,
                                                          {"restore reflected structural record"});
            std::optional<Status> first_failure;
            for (const auto& snapshot : snapshots) {
                // Supplemented reads require exact native snapshots.
                const auto restored =
                    snapshot.restoreForRollbackImpl(object, ctx, supplementaryActive(c));
                if (restored.encounteredError() && !first_failure)
                    first_failure.emplace(restored);
            }
            object.replaceGenericData(std::move(previous_generic_ptr));
            object.replaceDynamicData(std::move(previous_dynamic_ptr));
            return first_failure ? *first_failure : Status(std::monostate{});
        };
        const auto apply = [&]() -> Status {
            for (auto property_ptr : m_properties) {
                const auto& value = record.m_values.at(property_ptr);
                if (property_ptr->supportsResultOperations()) {
                    const auto status = property_ptr->assignImpl(object, value, ctx);
                    if (status.encounteredError())
                        return status;
                } else
                    property_ptr->assign(object, value);
            }
            if (m_bTextDynamicExtension || supplementaryActive(c))
                object.setDynamicProperties(record.m_dynamic);
            for (auto property_ptr : m_properties) {
                if (property_ptr->supportsResultOperations()) {
                    const auto valid = property_ptr->validateImpl(object, ctx);
                    if (valid.encounteredError())
                        return valid;
                } else
                    property_ptr->validate(std::as_const(object));
            }
            if (auto valid = requireObjectImpl(object, c, ctx); valid.encounteredError())
                return valid;
            if (auto valid = validateValuesImpl(CRecord{&object, {}}, ctx);
                valid.encounteredError())
                return valid;
            checkInline(object, c, true);
            if (finalize)
                finalize();
            return std::monostate{};
        };
        return ::lo6rs::detail::publish_with_rollback_impl(apply, rollback, ctx);
    }
    void publish(CObject& object, const CRecord& record, const CContext& c,
                 const std::function<void()>& finalize = {}) const {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(publishImpl(object, record, c, ctx, finalize));
    }
};

// Inline definitions keep the library header-only; the public contract above
// can be read independently of the staging and execution machinery.

inline CReflectedRecordLayout::CReflectedRecordLayout(const CClassInfo& cls)
    : m_class(detail::retain_serialization_class(cls)) {
    m_properties.reserve(cls.properties().size());
}

inline CReflectedRecordLayout::CReflectedRecordLayout(const CClassInfo& cls,
                                                      const CContext& context)
    : CReflectedRecordLayout(cls) {
    if (!context.classVisible(cls) || !detail::has_selected_profile(cls, context) ||
        (context.knowledge().m_pAssetContext && !context.knowledge().m_profiles.empty()))
        throw CLegacyException("contextual record requires an explicit effective class profile");
    auto selection_ptr = memory::make_shared<CFieldSelection>();
    selection_ptr->m_context.knowledge().m_profiles = context.knowledge().m_profiles;
    if (context.knowledge().m_pAssetContext)
        selection_ptr->m_context.knowledge().m_pAssetContext =
            context.knowledge().m_pAssetContext->freeze();
    for (const auto& field : detail::fields(cls, selection_ptr->m_context)) {
        const auto* property_ptr = field.m_pProperty;
        if (!property_ptr || property_ptr->readOnly() || property_ptr->hasManagedSetter() ||
            std::any_of(
                selection_ptr->m_fields.begin(), selection_ptr->m_fields.end(),
                [property_ptr](const auto& entry) { return entry.m_pProperty == property_ptr; }))
            throw CLegacyException(
                "contextual record requires distinct direct unmanaged properties");
        selection_ptr->m_fields.push_back({std::string(field.m_name), property_ptr});
    }
    m_pSelection = std::move(selection_ptr);
}

inline CResult<std::monostate>
CReflectedRecordLayout::tryValidateEffectiveDefinition(const CContext& c) const {
    CCallStackDebugContext ctx;
    if (m_pSelection && ((c.knowledge().m_pAssetContext && !c.knowledge().m_profiles.empty()) ||
                         detail::context_execution(c).m_bStructuralTextDocumentBody ||
                         detail::context_execution(c).m_observeStructuralEmbedded))
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
                               "contextual record requires independent effective class options"));
    if (!c.classVisible(*m_class.get()))
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
                               "reflected record requires its prepared effective class definition"));
    for (auto cls_ptr = m_class.get(); cls_ptr; cls_ptr = cls_ptr->parent()) {
        auto actual = c.selectedProfileImpl(*cls_ptr, ctx);
        if (actual.encounteredError())
            return CResult<std::monostate>::propagateFailure(actual);
        const CCompatibilityProfile* expected_ptr = nullptr;
        if (m_pSelection) {
            auto expected = m_pSelection->m_context.selectedProfileImpl(*cls_ptr, ctx);
            if (expected.encounteredError())
                return CResult<std::monostate>::propagateFailure(expected);
            expected_ptr = expected.value();
        }
        if (actual.value() != expected_ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
                                   "reflected record requires its prepared effective class definition"));
    }
    return std::monostate{};
}
inline void CReflectedRecordLayout::requireEffectiveDefinition(const CContext& c) const {
    (void)detail::legacy_result_value(tryValidateEffectiveDefinition(c));
}

inline std::optional<CBinaryTypeLayout> CReflectedRecordLayout::binaryDescription() const {
    requireComplete();
    if (m_pSelection || textFramed() || !m_ownedProperties.empty())
        return {};
    auto body = m_layout.binaryDescription();
    if (!body)
        return {};
    return CBinaryTypeLayout{"reflected-record",
                             {std::string(m_class.get()->name().m_programmatic)},
                             {std::move(*body)}};
}

template <class F> CReflectedRecordLayout& CReflectedRecordLayout::sequenceFields() {
    requireAdditionalFields();
    if constexpr (std::same_as<F, CText>) {
        requireNativePlan();
        if (m_bPackedFields)
            throw CLegacyException("packed bit groups require a binary record");
    }
    if (m_bTextDynamicExtension && !std::same_as<F, CText>)
        throw CLegacyException("dynamic extension requires native Text framing");
    m_layout.template sequenceFields<F>();
    m_bTextBody = std::same_as<F, CText>;
    return *this;
}

inline CReflectedRecordLayout& CReflectedRecordLayout::textDelimitedFields(char open, char close,
                                                                           char separator) {
    requireNativePlan();
    requireAdditionalFields();
    if (m_bPackedFields)
        throw CLegacyException("packed bit groups require a binary record");
    m_layout.textDelimitedFields(open, close, separator);
    m_bTextBody = true;
    return *this;
}

inline CReflectedRecordLayout&
CReflectedRecordLayout::textDynamicExtension(TextDynamicValueSyntax syntax) {
    if (!m_bTextBody || m_bTextDynamicExtension)
        throw CLegacyException("dynamic extension requires a single framed native Text suffix");
    const CTextDynamicExtension extension(syntax);
    CStreamRecordValue<CRecord> codec{
        [class_ref = m_class, extension](auto& in, CRecord& record, const CContext& c) {
            record.m_dynamic = extension.read(in.m_stream, *class_ref.get(), c);
        },
        [extension](auto& out, const CRecord& record, const CContext& c) {
            extension.write(out.m_stream, *record.m_pSource, c);
        }};
    m_layout.suffix(
        "dynamic extension", [](auto& record) -> auto& { return record; }, std::move(codec));
    m_bTextDynamicExtension = true;
    return *this;
}

template <class T>
    requires(detail::CRecordBinding<T>::SUPPORTED)
CReflectedRecordLayout& CReflectedRecordLayout::value(std::string_view name,
                                                      CStreamRecordValue<T> codec) {
    (void)detail::legacy_result_value(tryValue(name, std::move(codec)));
    return *this;
}

template <class T>
    requires(detail::CRecordBinding<T>::SUPPORTED)
CResult<std::monostate> CReflectedRecordLayout::tryValue(std::string_view name,
                                                       CStreamRecordValue<T> codec) {
    CCallStackDebugContext ctx;
    return bindImpl<T>(name, detail::CRecordBinding<T>::matches,
        [&](auto access) -> CResult<std::monostate> {
            m_layout.value(std::string(name), access, std::move(codec));
            return std::monostate{};
        }, ctx);
}

template <class... Field>
    requires((detail::CRecordBinding<typename Field::Value>::SUPPORTED && ...) &&
             sizeof...(Field) > 0)
CReflectedRecordLayout& CReflectedRecordLayout::bitFields(StreamBitOrder order,
                                                          StreamPaddingBit final_padding,
                                                          Field... fields) {
    requireAdditionalFields();
    if (m_bTextBody)
        throw CLegacyException("packed bit groups require a binary record");
    // Validate every binding before changing the builder. The tuple's
    // braced initializer evaluates in physical order, including duplicates.
    memory::Vector<const CProperty*> properties;
    auto member = [&]<class F>(F field) {
        using V = typename F::Value;
        const auto& property = resolveProperty(field.m_name);
        if (property.readOnly() || !detail::CRecordBinding<V>::matches(property.type()))
            throw CLegacyException("unsupported reflected bit property binding");
        if (std::find(m_properties.begin(), m_properties.end(), &property) != m_properties.end() ||
            std::find(properties.begin(), properties.end(), &property) != properties.end())
            throw CLegacyException("duplicate reflected bit property binding");
        properties.push_back(&property);
        if constexpr (requires { field.m_factory; }) {
            return bit_member_from(
                std::move(field.m_name), CAccess<V>{&property},
                [factory = std::move(field.m_factory), class_ref = m_class,
                 selection_ptr = m_pSelection](const CRecord& record, const CContext& c) {
                    const CValues values(*class_ref.get(), record, selection_ptr.get());
                    return std::invoke(factory, values, c);
                });
        } else {
            return bit_member(std::move(field.m_name), CAccess<V>{&property},
                              std::move(field.m_value));
        }
    };
    auto members = std::tuple{member(std::move(fields))...};
    auto codec = std::apply(
        [&](auto&&... bound) {
            return record_bit_group<CRecord>(order, final_padding, std::move(bound)...);
        },
        std::move(members));
    detail::CRecordAppendCheckpoint checkpoint(m_properties);
    m_properties.insert(m_properties.end(), properties.begin(), properties.end());
    m_layout.value("bit group", [](auto& record) -> auto& { return record; }, std::move(codec));
    m_bPackedFields = true;
    checkpoint.commit();
    return *this;
}

template <class T>
    requires std::derived_from<T, CObject>
CReflectedRecordLayout&
CReflectedRecordLayout::sharedObject(std::string_view name,
                                     CStreamRecordValue<std::shared_ptr<T>> codec) {
    return bindOwned<std::shared_ptr<T>>(
        name,
        [](const CType& type) { return shared_object_type<T>(type.nullable())->equals(type); },
        std::move(codec));
}

template <class T, class A>
    requires std::derived_from<T, CObject>
CReflectedRecordLayout& CReflectedRecordLayout::sharedObjects(
    std::string_view name, CStreamRecordValue<std::vector<std::shared_ptr<T>, A>> codec) {
    using Storage = std::vector<std::shared_ptr<T>, A>;
    return bindOwned<Storage>(
        name,
        [](const CType& type) {
            const auto* element_ptr = type.elementType();
            return element_ptr && sequence_type<std::shared_ptr<T>, A>(
                                      shared_object_type<T>(element_ptr->nullable()))
                                      ->equals(type);
        },
        std::move(codec));
}

template <class T>
    requires std::derived_from<T, CObject>
CReflectedRecordLayout& CReflectedRecordLayout::namedSharedObjects(
    std::string_view names, std::string_view objects,
    CStreamRecordValue<CNamedRecordSlots<std::shared_ptr<T>>> codec) {
    using Names = std::vector<std::string>;
    using Objects = std::vector<std::shared_ptr<T>>;
    using Slots = CNamedRecordSlots<std::shared_ptr<T>>;
    const auto* names_ptr = &resolveProperty(names);
    const auto* objects_ptr = &resolveProperty(objects);
    if (names_ptr->hasManagedSetter() || names_ptr->isRuntime() ||
        objects_ptr->hasManagedSetter() || objects_ptr->isRuntime())
        throw CLegacyException("named owning slots require direct native properties");
    detail::CRecordAppendCheckpoint checkpoint(m_ownedProperties);
    m_ownedProperties.push_back(objects_ptr);
    bindChecked<Names>(names, detail::CRecordBinding<Names>::matches, [&](auto name_access) {
        bindChecked<Objects>(
            objects,
            [](const CType& type) { return sequence_type(shared_object_type<T>())->equals(type); },
            [&](auto object_access) {
                CStreamRecordValue<CRecord> combined{
                    [codec, name_access, object_access](auto& in, CRecord& record,
                                                        const CContext& c) {
                        Slots slots;
                        codec.read(in, slots, c);
                        detail::unpack_named_shared_slots(slots, name_access(record),
                                                          object_access(record), c);
                    },
                    [codec, name_access, object_access](auto& out, const CRecord& record,
                                                        const CContext& c) {
                        auto slots = detail::pack_named_shared_slots(name_access(record),
                                                                     object_access(record), c);
                        codec.write(out, slots, c);
                    }};
                m_layout.value(
                    std::string(objects), [](auto& record) -> auto& { return record; },
                    std::move(combined));
            });
    });
    checkpoint.commit();
    return *this;
}

template <class T, std::size_t N>
    requires(detail::CRecordBinding<std::array<T, N>>::SUPPORTED)
CReflectedRecordLayout& CReflectedRecordLayout::arrayElement(std::string_view name, std::size_t index,
                                            CStreamRecordValue<T> codec) {
    (void)detail::legacy_result_value(tryArrayElement<T, N>(name, index, std::move(codec)));
    return *this;
}

template <class T, std::size_t N>
    requires(detail::CRecordBinding<std::array<T, N>>::SUPPORTED)
CResult<std::monostate> CReflectedRecordLayout::tryArrayElement(
    std::string_view name, std::size_t index, CStreamRecordValue<T> codec) {
    CCallStackDebugContext ctx;
    return bindArrayElementImpl<T, N>(name, index, [&](auto access) -> CResult<std::monostate> {
        m_layout.value(arrayFieldName(name, index), access, std::move(codec));
        return std::monostate{};
    }, ctx);
}

template <class T, std::size_t N, class... Local, class Factory>
    requires(sizeof...(Local) > 0 && detail::CRecordBinding<std::array<T, N>>::SUPPORTED)
CReflectedRecordLayout&
CReflectedRecordLayout::arrayElementFrom(std::string_view name, std::size_t index,
                                         std::tuple<CStreamRecordLocal<Local>...> keys,
                                         Factory factory) {
    return bindArrayElement<T, N>(name, index, [&](auto access) {
        m_layout.valueFrom(arrayFieldName(name, index), access, std::move(keys),
                           std::move(factory));
    });
}

template <class T>
    requires detail::RecordInlineObject<T>
CReflectedRecordLayout& CReflectedRecordLayout::inlineObject(std::string_view name,
                                                             const CReflectedRecordLayout& child) {
    auto codec = child.asValue<T>();
    return bindInline<T>(name, child, inlineTypeMatches<T>, std::move(codec));
}

template <class T>
    requires detail::RecordInlineObject<T>
CReflectedRecordLayout&
CReflectedRecordLayout::inlineTextObject(std::string_view name, const CReflectedRecordLayout& child,
                                         CTextKnownClassName identity) {
    return bindInline<T>(name, child, inlineTypeMatches<T>,
                         child.asTextValue<T>(std::move(identity)));
}

template <class T, class A>
    requires detail::RecordInlineObject<T> && detail::RecordInlineAllocator<A, T>
CReflectedRecordLayout&
CReflectedRecordLayout::inlineObjects(std::string_view name,
                                      std::shared_ptr<const CStreamCollectionCodec> boundary_ptr,
                                      const CReflectedRecordLayout& child) {
    return bindVector<T, A>(name, std::move(boundary_ptr), child, child.asValue<T>());
}

template <class T, class A>
    requires detail::RecordInlineObject<T> && detail::RecordInlineAllocator<A, T>
CReflectedRecordLayout& CReflectedRecordLayout::inlineTextObjects(
    std::string_view name, std::shared_ptr<const CStreamCollectionCodec> boundary_ptr,
    const CReflectedRecordLayout& child, CTextKnownClassName identity) {
    stream_detail::require_record_codec(boundary_ptr);
    require_stream_representation(boundary_ptr->representation(), StreamDocumentKind::TEXT);
    return bindVector<T, A>(name, std::move(boundary_ptr), child,
                            child.asTextValue<T>(std::move(identity)));
}

template <class T>
    requires detail::RecordInlineObject<T>
CReflectedRecordLayout&
CReflectedRecordLayout::inlineList(std::string_view name,
                                   std::shared_ptr<const CStreamCollectionCodec> boundary_ptr,
                                   const CReflectedRecordLayout& child) {
    return bindList<T>(name, std::move(boundary_ptr), child, child.asValue<T>());
}

template <class T>
    requires detail::RecordInlineObject<T>
CReflectedRecordLayout& CReflectedRecordLayout::inlineTextList(
    std::string_view name, std::shared_ptr<const CStreamCollectionCodec> boundary_ptr,
    const CReflectedRecordLayout& child, CTextKnownClassName identity) {
    stream_detail::require_record_codec(boundary_ptr);
    require_stream_representation(boundary_ptr->representation(), StreamDocumentKind::TEXT);
    return bindList<T>(name, std::move(boundary_ptr), child,
                       child.asTextValue<T>(std::move(identity)));
}

template <class T>
    requires detail::RecordInlineObject<T>
CReflectedRecordLayout&
CReflectedRecordLayout::textListBody(std::string_view name, const CReflectedRecordLayout& child,
                                     CTextKnownClassName identity, TextCollectionLayout layout) {
    if (!m_layout.emptyUnframed() || m_class.get()->properties().size() != 1)
        throw CLegacyException(
            "complete Text list body requires one property and an empty unframed layout");
    inlineTextList<T>(name, text_collection(layout), child, std::move(identity));
    m_bTextBody = true;
    m_bWholeTextList = true;
    return *this;
}

template <class T, class Derive>
CReflectedRecordLayout& CReflectedRecordLayout::local(std::string name, CStreamRecordLocal<T> key,
                                                      CStreamRecordValue<T> codec, Derive derive) {
    requireAdditionalFields();
    static_assert(std::same_as<std::invoke_result_t<const Derive&, const CValues&>, T>);
    m_layout.local(std::move(name), std::move(key), std::move(codec),
                   [class_ref = m_class, selection_ptr = m_pSelection,
                    derive = std::move(derive)](const CRecord& record) {
                       const CValues values(*class_ref.get(), record, selection_ptr.get());
                       return std::invoke(derive, values);
                   });
    return *this;
}

template <class T>
    requires(detail::CRecordBinding<T>::SUPPORTED && std::copy_constructible<T>)
CReflectedRecordLayout& CReflectedRecordLayout::valueAsLocal(std::string_view name,
                                                             CStreamRecordLocal<T> key,
                                                             CStreamRecordValue<T> codec) {
    return bind<T>(name, [&](auto access) {
        m_layout.valueAsLocal(std::string(name), access, std::move(key), std::move(codec));
    });
}

template <class Local, class Factory, class T>
    requires(detail::CRecordBinding<T>::SUPPORTED)
CReflectedRecordLayout& CReflectedRecordLayout::valueFrom(std::string_view name,
                                                          CStreamRecordLocal<Local> key,
                                                          Factory factory) {
    return valueFrom(name, std::tuple{std::move(key)}, std::move(factory));
}

template <class... Local, class Factory, class T>
    requires(sizeof...(Local) > 0 && detail::CRecordBinding<T>::SUPPORTED)
CReflectedRecordLayout&
CReflectedRecordLayout::valueFrom(std::string_view name,
                                  std::tuple<CStreamRecordLocal<Local>...> keys, Factory factory) {
    return bind<T>(name, [&](auto access) {
        m_layout.valueFrom(std::string(name), access, std::move(keys), std::move(factory));
    });
}

inline CReflectedRecordLayout&
CReflectedRecordLayout::checkValues(std::function<void(const CValues&)> check) {
    if (!check)
        throw CLegacyException("missing reflected record validation callback");
    m_checks.push_back(std::move(check));
    return *this;
}

inline CResult<std::monostate> CReflectedRecordLayout::tryCheckValues(ValueCheck check) {
    CCallStackDebugContext ctx;
    if (!check)
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
                               "missing reflected record validation callback"));
    m_checks.emplace_back(std::move(check));
    return std::monostate{};
}

template <std::integral T>
CReflectedRecordLayout&
CReflectedRecordLayout::constant(std::string name, T expected,
                                 std::shared_ptr<const CStreamIntegerCodec> codec_ptr) {
    requireAdditionalFields();
    m_layout.constant(std::move(name), expected, std::move(codec_ptr));
    return *this;
}

inline std::shared_ptr<const CReflectedRecordLayout> CReflectedRecordLayout::prepare() const {
    requireComplete();
    return memory::make_shared<CReflectedRecordLayout>(*this);
}

inline CStreamRecordValue<std::unique_ptr<CObject>> CReflectedRecordLayout::asUniqueValue() const {
    auto layout_ptr = prepare();
    if (!targetClass().constructible())
        throw CLegacyException("unique record body requires a constructible class");
    auto body = layout_ptr->m_layout.asValue();
    return {
        [layout_ptr, body](auto& in, std::unique_ptr<CObject>& value, const CContext& c) {
            requireOrdinaryEntry(c);
            if (c.knowledge().m_pAssetContext && !c.hasActiveAssetRead())
                throw CLegacyException(
                    "unique record body requires an enclosing asset read transaction");
            const auto child = c.nested();
            if (!child.limits().m_maxCollection)
                throw CLegacyException("unique record body exceeds collection limit");
            layout_ptr->requireEffectiveDefinition(child);
            auto object_ptr = layout_ptr->targetClass().create();
            layout_ptr->requireObject(*object_ptr, child);
            layout_ptr->requireOwnedReplacement(*object_ptr, child);
            CRecord record;
            body.read(in, record, c);
            layout_ptr->publish(*object_ptr, record, child);
            value = std::move(object_ptr);
        },
        [layout_ptr, body](auto& out, const std::unique_ptr<CObject>& value, const CContext& c) {
            requireOrdinaryEntry(c);
            const auto child = c.nested();
            if (!value || !child.limits().m_maxCollection)
                throw CLegacyException("missing unique record body or collection limit exceeded");
            layout_ptr->requireObject(*value, child);
            child.claimRecordObject(*value);
            body.write(out, layout_ptr->sourceRecord(*value), c);
        },
        layout_ptr->binaryDescription()};
}

template <class T>
    requires std::derived_from<T, CObject>
CStreamRecordValue<std::shared_ptr<T>> CReflectedRecordLayout::asSharedValue() const {
    auto layout_ptr = prepare();
    if (!targetClass().constructible() || !targetClass().isA(T::GetStaticClassInfo()) ||
        textFramed())
        throw CLegacyException(
            "shared record body requires a compatible constructible byte-oriented class");
    auto unique = layout_ptr->asUniqueValue();
    auto body = layout_ptr->m_layout.asValue();
    return {[unique](auto& in, std::shared_ptr<T>& value, const CContext& c) {
                std::unique_ptr<CObject> next;
                unique.read(in, next, c);
                auto owner_ptr = memory::share(std::move(next));
                auto typed_ptr = shared_object_cast<T>(owner_ptr);
                if (!typed_ptr)
                    throw CLegacyException(
                        "shared record factory returned an incompatible native class");
                value = std::move(typed_ptr);
            },
            [layout_ptr, body](auto& out, const std::shared_ptr<T>& value, const CContext& c) {
                requireOrdinaryEntry(c);
                const auto child = c.nested();
                if (!value || !child.limits().m_maxCollection)
                    throw CLegacyException(
                        "missing shared record body or collection limit exceeded");
                layout_ptr->requireObject(*value, child);
                child.claimRecordObject(*value, true);
                body.write(out, layout_ptr->sourceRecord(*value), c);
            }};
}

template <class T>
    requires detail::RecordInlineObject<T>
CStreamRecordValue<T> CReflectedRecordLayout::asValue() const {
    requireNativePlan();
    if (!m_ownedProperties.empty())
        throw CLegacyException("owning record cannot be embedded by value");
    if (m_class.get() != &T::GetStaticClassInfo())
        throw CLegacyException("inline record class mismatch");
    auto layout_ptr = prepare();
    auto body = layout_ptr->m_layout.asValue();
    return {[layout_ptr, body](auto& in, T& object, const CContext& c) {
                const auto child = c.nested();
                layout_ptr->requireObject(object, child);
                if (detail::context_execution(child).m_observeStructuralEmbedded)
                    detail::context_execution(child).m_observeStructuralEmbedded(object, child);
                CRecord record;
                body.read(in, record, c);
                layout_ptr->publish(object, record, child);
            },
            [layout_ptr, body](auto& out, const T& object, const CContext& c) {
                const auto child = c.nested();
                layout_ptr->requireObject(object, child);
                if (detail::context_execution(child).m_observeStructuralEmbedded)
                    detail::context_execution(child).m_observeStructuralEmbedded(object, child);
                child.claimRecordObject(object);
                body.write(out, layout_ptr->sourceRecord(object), c);
            },
            layout_ptr->binaryDescription()};
}

template <class T>
    requires detail::RecordInlineObject<T>
CStreamRecordValue<T> CReflectedRecordLayout::asTextValue(CTextKnownClassName identity) const {
    if (!textFramed())
        throw CLegacyException("Text class name requires a framed native Text body");
    auto body = asValue<T>();
    return {[body, identity](auto& in, T& object, const CContext& c) {
                identity.read(in.m_stream, T::GetStaticClassInfo(), c);
                body.read(in, object, c);
            },
            [body, identity](auto& out, const T& object, const CContext& c) {
                identity.write(out.m_stream, T::GetStaticClassInfo(), c);
                body.write(out, object, c);
            }};
}

inline CResult<std::string>
CReflectedRecordLayout::tryEncodeObject(const CObject& object, const CContext& c) const {
    using Result = CResult<std::string>;
    CCallStackDebugContext ctx;
    if (auto valid = ordinaryEntryImpl(c, ctx); valid.encounteredError())
        return Result::propagateFailure(valid);
    if (auto valid = requireObjectImpl(object, c, ctx); valid.encounteredError())
        return Result::propagateFailure(valid);
    stream_detail::CRecordTreeWriteScope scope(c);
    if (!scope.valid())
        LO6RS_FAIL(ctx, CError("expired structural tree write scope"));
    if (auto claimed = scope.options().tryClaimRecordObject(object); claimed.encounteredError())
        return Result::propagateFailure(claimed);
    auto record = sourceRecordImpl(object, ctx);
    if (record.encounteredError())
        return Result::propagateFailure(record);
    return m_layout.tryEncode(record.value(), scope.options());
}
inline std::string CReflectedRecordLayout::encodeObject(const CObject& object,
                                                        const CContext& c) const {
    return ::lo6rs::detail::legacy_property_result(tryEncodeObject(object, c));
}

template <class F>
    requires(std::same_as<F, CBinary> || std::same_as<F, CWire>)
CSupplementedRecord CReflectedRecordLayout::encodeSupplemented(const CObject& object,
                                                               const CContext& c) const {
    requireSupplementaryOptions(c);
    CSupplementaryScope scope(c);
    const auto& options = scope.options();
    requireObject(object, options);
    CInventory inventory;
    CPath path;
    collectSupplementary(object, path, inventory, c);
    auto primary = m_layout.encode(sourceRecord(object), options);
    auto metadata = inventory.template encode<F>(
        c, std::min(c.limits().m_maxBlobBytes, c.limits().m_maxGraphBytes - primary.size()));
    return {std::move(primary), std::move(metadata)};
}

template <class F>
    requires(std::same_as<F, CBinary> || std::same_as<F, CWire>)
void CReflectedRecordLayout::readSupplemented(std::istream& in, std::size_t size,
                                              std::istream& supplementary,
                                              std::size_t supplementary_size, CObject& object,
                                              const CContext& c) const {
    requireSupplementaryOptions(c);
    if (size > c.limits().m_maxGraphBytes ||
        supplementary_size > c.limits().m_maxGraphBytes - size ||
        supplementary_size > c.limits().m_maxBlobBytes || !in || !supplementary)
        throw CLegacyException("supplementary record input exceeds byte budget or is unreadable");
    CSupplementaryScope scope(c);
    auto options = scope.options();
    requireObject(object, options);
    requireOwnedReplacement(object, options);
    auto record = readExactRecord(in, size, options);
    auto inventory = CInventory::decode<F>(supplementary, supplementary_size, c);
    const auto expected = inventory.template encode<F>(c, supplementary_size);
    CPath path;
    record.m_dynamic = inventory.take(path, *m_class.get());
    for (const auto& binding : m_supplementaryBindings)
        binding.m_apply(&record, nullptr, path, inventory);
    inventory.requireConsumed();
    publish(object, record, options, [&] {
        CInventory actual;
        collectSupplementary(object, path, actual, c);
        if (actual.template encode<F>(c, supplementary_size) != expected)
            throw CLegacyException("native assignment changed supplementary metadata");
    });
}

inline void CReflectedRecordLayout::writeTextPrefix(std::ostream& out, const CObject& object,
                                                    const CContext& c) const {
    requireOrdinaryEntry(c);
    if (!textFramed() || !out)
        throw CLegacyException("Text prefix requires a writable framed Text body");
    requireObject(object, c);
    detail::literal(
        out, m_layout.encodeTextIndented(sourceRecord(object), c, out.iword(CText::depthSlot())));
}

inline void CReflectedRecordLayout::readTextPrefix(std::istream& in, CObject& object,
                                                   const CContext& c,
                                                   const std::function<void()>& check_end,
                                                   const std::function<void()>& finalize) const {
    requireOrdinaryEntry(c);
    if (!textFramed() || !in)
        throw CLegacyException("Text prefix requires a readable framed Text body");
    detail::CAssetReadScope scope(c);
    const auto& options = scope.options();
    requireObject(object, options);
    detail::CLimitedInput limited(in.rdbuf(), options.limits().m_maxGraphBytes);
    std::istream source(&limited);
    auto record = m_layout.readPrefix(source, options);
    if (!source)
        throw CLegacyException("Text prefix read failed");
    detail::require_text_extension_boundary(in, limited.remaining());
    if (check_end)
        check_end();
    publish(object, record, options, finalize);
    scope.commit();
}

inline void CReflectedRecordLayout::readObject(std::istream& in, std::size_t size, CObject& object,
                                               const CContext& c) const {
    requireOrdinaryEntry(c);
    if (size > c.limits().m_maxGraphBytes || !in)
        throw CLegacyException("reflected record input exceeds byte budget or is unreadable");
    detail::CAssetReadScope scope(c);
    auto options = scope.options();
    requireObject(object, options);
    requireOwnedReplacement(object, options);
    auto record = readExactRecord(in, size, options);
    publish(object, record, options);
    scope.commit();
}
} // namespace lo6rs::serialization
