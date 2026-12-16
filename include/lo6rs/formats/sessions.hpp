/** @file
 * @brief Borrowed per-document representation and graph envelope contracts.
 */
#pragma once
#include <lo6rs/binary/layouts.hpp>
#include <lo6rs/failure_reporting.hpp>
#include <lo6rs/formats/opaque.hpp>
#include <lo6rs/formats/integer_shape.hpp>
#include <functional>
#include <istream>
#include <ostream>
#include <span>

namespace lo6rs::serialization {
struct CInlineGraphReference {
    std::string m_name, m_identity;
};
struct CInlineGraphRecord {
    CInlineGraphReference m_reference;
    std::string m_body;
};
// Borrowed schema information, valid only during a synchronous codec call.
struct CSerializationFieldContext {
    const CClassInfo* m_pOwner{};
    const CProperty* m_pProperty{};
    const CType* m_pType{};
    std::string_view m_name{};
    std::size_t m_sequenceDepth{};
};
struct CContext;
// A synchronous document session supplies representation choices to the existing
// Binary codecs. No thread-local state or additional native codec instantiations.
enum class BinaryIntegerEncoding { FIXED_LITTLE_ENDIAN, ZIGZAG_VARUINT };
enum class StreamStringRole { VALUE, CLASS_NAME, SCHEMA, ENUM_NAME, RESOURCE_NAME };
/// Borrowed synchronous value-encoding service for a document operation.
/// The service must outlive every Context copy used by its codecs.
class CStreamValueAccess {
public:
    virtual ~CStreamValueAccess() = default;
    virtual CResult<std::monostate> writeIntegerImpl(std::ostream&, std::uint64_t,
                                                     CStreamIntegerShape,
                                                     CCallStackDebugContext&) const = 0;
    virtual CResult<std::uint64_t> readIntegerImpl(std::istream&, CStreamIntegerShape,
                                                   CCallStackDebugContext&) const = 0;
    /// Optional IEEE bit-pattern encoding. False/nullopt leaves the stream
    /// untouched and selects the native format's floating representation.
    virtual CResult<bool> writeFloatingBitsImpl(std::ostream&, std::uint64_t, unsigned,
                                                CCallStackDebugContext&) const {
        return false;
    }
    virtual CResult<std::optional<std::uint64_t>>
    readFloatingBitsImpl(std::istream&, unsigned, CCallStackDebugContext&) const {
        return std::optional<std::uint64_t>{};
    }
    /// Optional Boolean binding; absent hooks leave the stream untouched.
    virtual CResult<bool> writeBooleanImpl(std::ostream&, bool, CCallStackDebugContext&) const {
        return false;
    }
    virtual CResult<std::optional<bool>> readBooleanImpl(std::istream&,
                                                         CCallStackDebugContext&) const {
        return std::optional<bool>{};
    }
#if LO6RS_HAS_EXCEPTIONS
    // Temporary wrappers for the old format dispatch. New callers pass the
    // active context to the virtual Impl functions, never catch/rethrow here.
    /// @exceptionsonly
    void writeInteger(std::ostream& out, std::uint64_t bits, CStreamIntegerShape shape) const {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(writeIntegerImpl(out, bits, shape, context));
    }
    /// @exceptionsonly
    std::uint64_t readInteger(std::istream& in, CStreamIntegerShape shape) const {
        CCallStackDebugContext context;
        return detail::legacy_result_value(readIntegerImpl(in, shape, context));
    }
    /// @exceptionsonly
    bool writeFloatingBits(std::ostream& out, std::uint64_t bits, unsigned bytes) const {
        CCallStackDebugContext context;
        return detail::legacy_result_value(writeFloatingBitsImpl(out, bits, bytes, context));
    }
    /// @exceptionsonly
    std::optional<std::uint64_t> readFloatingBits(std::istream& in, unsigned bytes) const {
        CCallStackDebugContext context;
        return detail::legacy_result_value(readFloatingBitsImpl(in, bytes, context));
    }
    /// @exceptionsonly
    bool writeBoolean(std::ostream& out, bool value) const {
        CCallStackDebugContext context;
        return detail::legacy_result_value(writeBooleanImpl(out, value, context));
    }
    /// @exceptionsonly
    std::optional<bool> readBoolean(std::istream& in) const {
        CCallStackDebugContext context;
        return detail::legacy_result_value(readBooleanImpl(in, context));
    }
#endif
    virtual CResult<std::monostate>
    writeStringImpl(std::ostream&, std::string_view, const CContext&, CCallStackDebugContext&,
                    StreamStringRole = StreamStringRole::VALUE) const = 0;
    virtual CResult<std::string>
    readStringImpl(std::istream&, const CContext&, CCallStackDebugContext&,
                   StreamStringRole = StreamStringRole::VALUE) const = 0;
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void writeString(std::ostream& out, std::string_view value, const CContext& c,
                     StreamStringRole role = StreamStringRole::VALUE) const {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(writeStringImpl(out, value, c, context, role));
    }
    /// @exceptionsonly
    std::string readString(std::istream& in, const CContext& c,
                           StreamStringRole role = StreamStringRole::VALUE) const {
        CCallStackDebugContext context;
        return detail::legacy_result_value(readStringImpl(in, c, context, role));
    }
#endif
    virtual bool preservesOpaqueValues() const noexcept = 0;
};
// Property collection structure is distinct from graph table cardinality.
// Nullopt means the reader must probe the configured end boundary.
/// Physical property-collection framing, not graph-table framing or byte length.
/// A missing read count selects item probing; callers probe only between items.
class CStreamCollectionAccess {
public:
    virtual ~CStreamCollectionAccess() = default;
    // Shared result contracts; the same diagnostic context follows the collection.
    virtual CResult<std::monostate> beginWriteImpl(std::ostream& out, std::size_t n,
                                                   const CContext& c,
                                                   CCallStackDebugContext&) const = 0;
    virtual CResult<std::monostate> itemBeginWriteImpl(std::ostream& out, const CContext& c,
                                                       std::size_t index,
                                                       CCallStackDebugContext&) const = 0;
    virtual CResult<std::monostate> itemEndWriteImpl(std::ostream& out, const CContext& c,
                                                     CCallStackDebugContext&) const = 0;
    virtual CResult<std::monostate> endWriteImpl(std::ostream& out, const CContext& c,
                                                 CCallStackDebugContext&) const = 0;
    virtual CResult<std::optional<std::size_t>> beginReadImpl(std::istream& in, const CContext& c,
                                                              CCallStackDebugContext&) const = 0;
    virtual CResult<bool> hasItemImpl(std::istream& in, const CContext& c,
                                      CCallStackDebugContext&) const = 0;
    virtual CResult<std::monostate> itemBeginReadImpl(std::istream& in, const CContext& c,
                                                      std::size_t index,
                                                      CCallStackDebugContext&) const = 0;
    virtual CResult<std::monostate> itemEndReadImpl(std::istream& in, const CContext& c,
                                                    CCallStackDebugContext&) const = 0;
    virtual CResult<std::monostate> endReadImpl(std::istream& in, const CContext& c,
                                                CCallStackDebugContext&) const = 0;
#if LO6RS_HAS_EXCEPTIONS
    // Temporary wrappers for legacy collection and record traversal.
    /// @exceptionsonly
    void beginWrite(std::ostream& out, std::size_t n, const CContext& c) const {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(beginWriteImpl(out, n, c, context));
    }
    /// @exceptionsonly
    void itemBeginWrite(std::ostream& out, const CContext& c, std::size_t index) const {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(itemBeginWriteImpl(out, c, index, context));
    }
    /// @exceptionsonly
    void itemEndWrite(std::ostream& out, const CContext& c) const {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(itemEndWriteImpl(out, c, context));
    }
    /// @exceptionsonly
    void endWrite(std::ostream& out, const CContext& c) const {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(endWriteImpl(out, c, context));
    }
    /// @exceptionsonly
    std::optional<std::size_t> beginRead(std::istream& in, const CContext& c) const {
        CCallStackDebugContext context;
        return detail::legacy_result_value(beginReadImpl(in, c, context));
    }
    /// @exceptionsonly
    bool hasItem(std::istream& in, const CContext& c) const {
        CCallStackDebugContext context;
        return detail::legacy_result_value(hasItemImpl(in, c, context));
    }
    /// @exceptionsonly
    void itemBeginRead(std::istream& in, const CContext& c, std::size_t index) const {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(itemBeginReadImpl(in, c, index, context));
    }
    /// @exceptionsonly
    void itemEndRead(std::istream& in, const CContext& c) const {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(itemEndReadImpl(in, c, context));
    }
    /// @exceptionsonly
    void endRead(std::istream& in, const CContext& c) const {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(endReadImpl(in, c, context));
    }
#endif
};
// A physical graph envelope operates on staged records, never on native
// application objects. The shared graph engine owns discovery and identity.
enum class StreamGraphBodyMode { STREAMED, STAGED };
class CStreamGraphEnvelopeAccess {
public:
    virtual ~CStreamGraphEnvelopeAccess() = default;
    virtual StreamGraphBodyMode bodyMode() const noexcept {
        return StreamGraphBodyMode::STAGED;
    }
    // Streamed envelopes return only record headers, leaving the stream at
    // the first body. The engine invokes these boundaries after decoding.
    virtual bool supportsResultRead(const CFormat&, const CContext&) const noexcept {
        return true;
    }
    virtual CResult<memory::Vector<CInlineGraphRecord>>
    readImpl(std::istream&, const CFormat&, const CContext&, CCallStackDebugContext&) const = 0;
    virtual CResult<std::monostate> finishBodyImpl(std::istream&, const CFormat&, const CContext&,
                                                   CCallStackDebugContext& ctx) const {
        LO6RS_FAIL(
            ctx, CError(ErrorCode::INVALID_GRAPH_ENVELOPE, "missing streamed graph body boundary"));
    }
    virtual CResult<std::monostate> finishImpl(std::istream&, const CFormat&, const CContext&,
                                               CCallStackDebugContext& ctx) const {
        LO6RS_FAIL(
            ctx, CError(ErrorCode::INVALID_GRAPH_ENVELOPE, "missing streamed graph end boundary"));
    }
#if LO6RS_HAS_EXCEPTIONS
    // Transitional virtual adapters: built-in components preserve legacy-only
    // custom format grammars here, never inside the native result contract.
    /// @exceptionsonly
    virtual memory::Vector<CInlineGraphRecord> read(std::istream& in, const CFormat& f,
                                                    const CContext& c) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(readImpl(in, f, c, ctx));
    }
    /// @exceptionsonly
    virtual void finishBody(std::istream& in, const CFormat& f, const CContext& c) const {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(finishBodyImpl(in, f, c, ctx));
    }
    /// @exceptionsonly
    virtual void finish(std::istream& in, const CFormat& f, const CContext& c) const {
        CCallStackDebugContext ctx;
        (void)detail::legacy_result_value(finishImpl(in, f, c, ctx));
    }
    // The write contract is still legacy and is not a disabled-mode capability.
    /// @exceptionsonly
    virtual void write(std::ostream&, std::span<const CInlineGraphRecord>, const CFormat&,
                       const CContext&) const = 0;
#endif
};
/// Ordered value descriptors matching a verified source layout.
struct CBinaryRecoveredField {
    memory::Vector<std::shared_ptr<const CType>> m_types;
    bool m_bDifferentLayout = false;
};
/// Per-document services for configured Binary, including schema and opaque evidence.
/// Default recovery hooks fail closed; an implementation must opt in to replay.
class CBinaryDocumentSession {
public:
    virtual ~CBinaryDocumentSession() = default;
    virtual BinaryIntegerEncoding integerEncoding() const noexcept = 0;
    virtual CResult<std::monostate> writeCountImpl(std::ostream&, std::size_t,
                                                   CCallStackDebugContext&) = 0;
    virtual CResult<std::size_t> readCountImpl(std::istream&, CCallStackDebugContext&) = 0;
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void writeCount(std::ostream& out, std::size_t count) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(writeCountImpl(out, count, context));
    }
    /// @exceptionsonly
    std::size_t readCount(std::istream& in) {
        CCallStackDebugContext context;
        return detail::legacy_result_value(readCountImpl(in, context));
    }
#endif
    virtual CResult<std::monostate> writeReferenceImpl(std::ostream&, std::string_view,
                                                       const CContext&,
                                                       CCallStackDebugContext&) = 0;
    virtual CResult<std::string> readReferenceImpl(std::istream&, const CContext&,
                                                   CCallStackDebugContext&) = 0;
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void writeReference(std::ostream& out, std::string_view id, const CContext& c) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(writeReferenceImpl(out, id, c, context));
    }
    /// @exceptionsonly
    std::string readReference(std::istream& in, const CContext& c) {
        CCallStackDebugContext context;
        return detail::legacy_result_value(readReferenceImpl(in, c, context));
    }
#endif
    virtual bool requiresDocumentEnd() const noexcept = 0;
    virtual CResult<std::monostate> writeStringImpl(std::ostream&, std::string_view,
                                                    const CContext&, CCallStackDebugContext&,
                                                    StreamStringRole = StreamStringRole::VALUE) = 0;
    virtual CResult<std::string> readStringImpl(std::istream&, const CContext&,
                                                CCallStackDebugContext&,
                                                StreamStringRole = StreamStringRole::VALUE) = 0;
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void writeString(std::ostream& out, std::string_view value, const CContext& c,
                     StreamStringRole role = StreamStringRole::VALUE) {
        CCallStackDebugContext context;
        (void)detail::legacy_result_value(writeStringImpl(out, value, c, context, role));
    }
    /// @exceptionsonly
    std::string readString(std::istream& in, const CContext& c,
                           StreamStringRole role = StreamStringRole::VALUE) {
        CCallStackDebugContext context;
        return detail::legacy_result_value(readStringImpl(in, c, context, role));
    }
#endif
    /// Native callers must not bypass a legacy catalog-specific override.
    virtual bool supportsResultResourceNames() const noexcept {
        return false;
    }
    /// Native implementations may use the ordinary resource-name string role.
    virtual CResult<std::monostate> writeResourceNameImpl(std::ostream& out,
                                                          [[maybe_unused]] std::string_view catalog,
                                                          std::string_view name, const CContext& c,
                                                          CCallStackDebugContext& ctx) {
        if (!supportsResultResourceNames())
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "resource-name session not migrated"));
        return writeStringImpl(out, name, c, ctx, StreamStringRole::RESOURCE_NAME);
    }
    virtual CResult<std::string> readResourceNameImpl(std::istream& in,
                                                      [[maybe_unused]] std::string_view catalog,
                                                      const CContext& c,
                                                      CCallStackDebugContext& ctx) {
        if (!supportsResultResourceNames())
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "resource-name session not migrated"));
        return readStringImpl(in, c, ctx, StreamStringRole::RESOURCE_NAME);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// Catalog-aware resource references retain the named representation by default.
    /// @exceptionsonly
    virtual void writeResourceName(std::ostream& out, std::string_view, std::string_view name,
                                   const CContext& c) {
        writeString(out, name, c, StreamStringRole::RESOURCE_NAME);
    }
    /// @exceptionsonly
    virtual std::string readResourceName(std::istream& in, std::string_view, const CContext& c) {
        return readString(in, c, StreamStringRole::RESOURCE_NAME);
    }
#endif
    virtual void writeClass(std::ostream&, std::string_view, const CContext&) = 0;
    virtual CResult<std::string> readClassImpl(std::istream&, const CContext&,
                                               CCallStackDebugContext&) = 0;
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    std::string readClass(std::istream& in, const CContext& c) {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value(readClassImpl(in, c, ctx));
    }
#endif
    virtual void registerObject(const CClassInfo&, const CContext&) = 0;
    virtual CResult<std::monostate> registerObjectImpl(const CClassInfo& cls, const CContext& c,
                                                       CCallStackDebugContext& ctx) {
#if LO6RS_HAS_EXCEPTIONS
        (void)ctx;
        registerObject(cls, c);
        return std::monostate{};
#else
        (void)cls;
        (void)c;
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "legacy class registration requires exceptions"));
#endif
    }
    /// One stable description (or ordinary reflection) per class and operation.
#if LO6RS_HAS_EXCEPTIONS
    // Legacy schema callback, pending reflected schema migration.
    /// @exceptionsonly
    virtual const std::optional<CBinaryTypeLayout>& inlineClassDescription(const CClassInfo&,
                                                                           const CContext&) {
        throw CLegacyException("selected embedded class schema unavailable in this session");
    }
#endif
    virtual CResult<const std::optional<CBinaryTypeLayout>*>
    inlineClassDescriptionImpl(const CClassInfo& cls, const CContext& c,
                               CCallStackDebugContext& ctx) {
#if LO6RS_HAS_EXCEPTIONS
        // Compatibility with third-party sessions that implement only the old callback.
        (void)ctx;
        return &inlineClassDescription(cls, c);
#else
        (void)cls;
        (void)c;
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "selected embedded class schema unavailable in this session"));
#endif
    }
    virtual CResult<const memory::Vector<std::string>*>
    readOrderImpl(const CClassInfo& cls, const CContext& c, CCallStackDebugContext& ctx) {
#if LO6RS_HAS_EXCEPTIONS
        (void)ctx;
        return readOrder(cls, c);
#else
        (void)cls;
        (void)c;
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "legacy class reconciliation requires exceptions"));
#endif
    }
    virtual const memory::Vector<std::string>* readOrder(const CClassInfo&, const CContext&) = 0;
    virtual void writePayload(std::ostream&, const CContext&,
                              const std::function<void(std::ostream&)>&) = 0;
    using PayloadWriter = std::function<CResult<std::monostate>(std::ostream&)>;
    virtual CResult<std::monostate> writePayloadImpl(std::ostream& out, const CContext& c,
                                                     const PayloadWriter& value,
                                                     CCallStackDebugContext& ctx) {
#if LO6RS_HAS_EXCEPTIONS
        (void)ctx;
        writePayload(out, c, [&](std::ostream& target) {
            (void)detail::legacy_result_value(value(target));
        });
        return std::monostate{};
#else
        (void)out;
        (void)c;
        (void)value;
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "legacy payload framing requires exceptions"));
#endif
    }
    virtual void readPayload(std::istream&, const CContext&,
                             const std::function<void(std::istream&)>&) = 0;
    virtual void skipPayload(std::istream&, const CContext&) = 0;
    // Default implementations retain the fail-closed behavior for existing
    // consumer sessions; only proven document profiles opt into recovery.
    virtual std::shared_ptr<const COpaqueStreamProvenance> opaqueProvenance() const {
        return {};
    }
    virtual std::string_view opaqueFormatId() const noexcept {
        return {};
    }
    virtual bool acceptsOpaque(const CGenericData&) const noexcept {
        return false;
    }
#if LO6RS_HAS_EXCEPTIONS
    // Legacy recovery callback, pending payload dispatch migration.
    /// @exceptionsonly
    virtual CGenericValue captureOpaque(std::istream&, const CContext&) {
        throw CLegacyException("binary opaque payload recovery is unavailable");
    }
#endif
    virtual const CBinaryRecoveredField* recoveredField(const CClassInfo&, std::string_view) const {
        return nullptr;
    }
    // Result-based recovery notification is independent of payload dispatch.
    virtual CResult<std::monostate> noteTypedRecoveryImpl(CCallStackDebugContext& context) {
        LO6RS_FAIL(context, CError("typed binary recovery unavailable"));
    }
    [[nodiscard]] CResult<std::monostate> tryNoteTypedRecovery() {
        CCallStackDebugContext context;
        return noteTypedRecoveryImpl(context);
    }
#if LO6RS_HAS_EXCEPTIONS
    // Transitional adapter for the existing Binary object reader.
    /// @exceptionsonly
    void noteTypedRecovery() {
        (void)detail::legacy_result_value(tryNoteTypedRecovery());
    }
#endif
    virtual CResult<const memory::Vector<std::string>*>
    writeOrderImpl(const CObject& object, const CContext& c, CCallStackDebugContext& ctx) {
#if LO6RS_HAS_EXCEPTIONS
        (void)ctx;
        return writeOrder(object, c);
#else
        (void)object;
        (void)c;
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "legacy retained class reconciliation requires exceptions"));
#endif
    }
    virtual const memory::Vector<std::string>* writeOrder(const CObject&, const CContext&) {
        return nullptr;
    }
};
// Optional lexical framing for named formats. Core serialization never
// assumes that a format uses whitespace, braces or semicolons.
struct CNamedFieldLayoutCodec {
    std::string (*m_pReadSpace)(std::istream&, std::size_t);
    void (*m_pBegin)(std::ostream&);
    void (*m_pField)(std::ostream&, std::string_view, std::string_view, std::string_view,
                     const CContext&);
    void (*m_pFieldEnd)(std::ostream&);
    void (*m_pEnd)(std::ostream&, std::string_view, const CContext&);
    // Optional canonical opening of a newly inserted field, for layouts whose
    // indentation depends on the current nesting level.
    void (*m_pNewField)(std::ostream&, std::string_view){};
};
struct CInlineGraphFraming {
    void (*m_pWriteReference)(std::ostream&, const CInlineGraphReference&, const CContext&);
    CInlineGraphReference (*m_pReadReference)(std::istream&, const CContext&);
    void (*m_pDefinitionSeparator)(std::ostream&);
    memory::Vector<CInlineGraphRecord> (*m_pReadDocument)(std::istream&, const CContext&);
};
} // namespace lo6rs::serialization
