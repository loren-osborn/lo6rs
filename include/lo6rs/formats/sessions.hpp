/** @file
 * @brief Borrowed per-document representation and graph envelope contracts.
 */
#pragma once
#include <lo6rs/formats/opaque.hpp>
#include <functional>
#include <istream>
#include <ostream>
#include <span>

namespace lo6rs::serialization {
struct CInlineGraphReference {
    std::string name, identity;
};
struct CInlineGraphRecord {
    CInlineGraphReference reference;
    std::string body;
};
// Borrowed schema information, valid only during a synchronous codec call.
struct CSerializationFieldContext {
    const CClassInfo* owner{};
    const CProperty* property{};
    const CType* type{};
    std::string_view name{};
    std::size_t sequence_depth{};
};
struct Context;
// A synchronous document session supplies representation choices to the existing
// Binary codecs. No thread-local state or additional native codec instantiations.
enum class BinaryIntegerEncoding { fixed_little_endian, zigzag_varuint };
enum class StreamStringRole { value, class_name, schema, enum_name, resource_name };
using BinaryStringRole = StreamStringRole; // compatibility spelling
// Semantic integer storage, independent of the selected physical encoding.
enum class StreamSignedness { unsigned_value, signed_value };
struct CStreamIntegerShape {
    unsigned bytes;
    StreamSignedness signedness;
};
/// Borrowed synchronous value-encoding service for a document operation.
/// The service must outlive every Context copy used by its codecs.
class CStreamValueAccess {
public:
    virtual ~CStreamValueAccess() = default;
    virtual void write_integer(std::ostream&, std::uint64_t, CStreamIntegerShape) const = 0;
    virtual std::uint64_t read_integer(std::istream&, CStreamIntegerShape) const = 0;
    virtual void write_string(std::ostream&, std::string_view, const Context&,
                              StreamStringRole = StreamStringRole::value) const = 0;
    virtual std::string read_string(std::istream&, const Context&,
                                    StreamStringRole = StreamStringRole::value) const = 0;
    virtual bool preserves_opaque_values() const noexcept = 0;
};
// Property collection structure is distinct from graph table cardinality.
// Nullopt means the reader must probe the configured end boundary.
/// Physical property-collection framing, not graph-table framing or byte length.
/// A missing read count selects item probing; callers probe only between items.
class CStreamCollectionAccess {
public:
    virtual ~CStreamCollectionAccess() = default;
    virtual void begin_write(std::ostream&, std::size_t, const Context&) const = 0;
    virtual void item_begin_write(std::ostream&, const Context&, std::size_t) const = 0;
    virtual void item_end_write(std::ostream&, const Context&) const = 0;
    virtual void end_write(std::ostream&, const Context&) const = 0;
    virtual std::optional<std::size_t> begin_read(std::istream&, const Context&) const = 0;
    virtual bool has_item(std::istream&, const Context&) const = 0;
    virtual void item_begin_read(std::istream&, const Context&, std::size_t) const = 0;
    virtual void item_end_read(std::istream&, const Context&) const = 0;
    virtual void end_read(std::istream&, const Context&) const = 0;
};
// A physical graph envelope operates on staged records, never on native
// application objects. The shared graph engine owns discovery and identity.
enum class StreamGraphBodyMode { streamed, staged };
class CStreamGraphEnvelopeAccess {
public:
    virtual ~CStreamGraphEnvelopeAccess() = default;
    virtual StreamGraphBodyMode body_mode() const noexcept {
        return StreamGraphBodyMode::staged;
    }
    // Streamed envelopes return only record headers, leaving the stream at
    // the first body. The engine invokes these boundaries after decoding.
    virtual void finish_body(std::istream&, const Format&, const Context&) const {
        throw Error("missing streamed graph body boundary");
    }
    virtual void finish(std::istream&, const Format&, const Context&) const {
        throw Error("missing streamed graph end boundary");
    }
    virtual void write(std::ostream&, std::span<const CInlineGraphRecord>, const Format&,
                       const Context&) const = 0;
    virtual memory::Vector<CInlineGraphRecord> read(std::istream&, const Format&,
                                                   const Context&) const = 0;
};
/// Per-document services for configured Binary, including schema and opaque evidence.
/// Default recovery hooks fail closed; an implementation must opt in to replay.
class CBinaryDocumentSession {
public:
    virtual ~CBinaryDocumentSession() = default;
    virtual BinaryIntegerEncoding integer_encoding() const noexcept = 0;
    virtual void write_count(std::ostream&, std::size_t) = 0;
    virtual std::size_t read_count(std::istream&) = 0;
    virtual void write_reference(std::ostream&, std::string_view, const Context&) = 0;
    virtual std::string read_reference(std::istream&, const Context&) = 0;
    virtual bool requires_document_end() const noexcept = 0;
    virtual void write_string(std::ostream&, std::string_view, const Context&,
                              BinaryStringRole = BinaryStringRole::value) = 0;
    virtual std::string read_string(std::istream&, const Context&,
                                    BinaryStringRole = BinaryStringRole::value) = 0;
    virtual void write_class(std::ostream&, std::string_view, const Context&) = 0;
    virtual std::string read_class(std::istream&, const Context&) = 0;
    virtual void register_object(const CClassInfo&, const Context&) = 0;
    virtual const memory::Vector<std::string>* read_order(const CClassInfo&, const Context&) = 0;
    virtual void write_payload(std::ostream&, const Context&,
                               const std::function<void(std::ostream&)>&) = 0;
    virtual void read_payload(std::istream&, const Context&,
                              const std::function<void(std::istream&)>&) = 0;
    virtual void skip_payload(std::istream&, const Context&) = 0;
    // Default implementations retain the fail-closed behavior for existing
    // consumer sessions; only proven document profiles opt into recovery.
    virtual std::shared_ptr<const COpaqueStreamProvenance> opaque_provenance() const {
        return {};
    }
    virtual std::string_view opaque_format_id() const noexcept {
        return {};
    }
    virtual bool accepts_opaque(const CGenericData&) const noexcept {
        return false;
    }
    virtual CGenericValue capture_opaque(std::istream&, const Context&) {
        throw Error("binary opaque payload recovery is unavailable");
    }
    virtual const memory::Vector<std::string>* write_order(const CObject&, const Context&) {
        return nullptr;
    }
};
// Optional lexical framing for named formats. Core serialization never
// assumes that a format uses whitespace, braces or semicolons.
struct CNamedFieldLayoutCodec {
    std::string (*read_space)(std::istream&, std::size_t);
    void (*begin)(std::ostream&);
    void (*field)(std::ostream&, std::string_view, std::string_view, std::string_view,
                  const Context&);
    void (*field_end)(std::ostream&);
    void (*end)(std::ostream&, std::string_view, const Context&);
    // Optional canonical opening of a newly inserted field, for layouts whose
    // indentation depends on the current nesting level.
    void (*new_field)(std::ostream&, std::string_view){};
};
struct CInlineGraphFraming {
    void (*write_reference)(std::ostream&, const CInlineGraphReference&, const Context&);
    CInlineGraphReference (*read_reference)(std::istream&, const Context&);
    void (*definition_separator)(std::ostream&);
    memory::Vector<CInlineGraphRecord> (*read_document)(std::istream&, const Context&);
};
} // namespace lo6rs::serialization
