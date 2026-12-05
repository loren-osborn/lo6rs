/** @file
 * @brief Owning reconstructed graph, original identities and recovery evidence.
 */
#pragma once
#include <lo6rs/serialization.hpp>

namespace lo6rs::serialization {
namespace detail {
class CGraphReadSession;
}
/// Owns one shared reference to each reconstructed node. Raw pointer fields remain borrowed.
class CObjectGraph {
    memory::Vector<std::shared_ptr<CObject>> nodes_;
    memory::Vector<std::string> identities_;
    ObjectIdentityEncoding encoding_ = ObjectIdentityEncoding::sequential;
    memory::String identity_format_;
    friend class detail::CGraphReadSession;
    friend class CCompiledBinaryFormat;
    std::shared_ptr<const COpaqueStreamProvenance> stream_provenance_;
    memory::Vector<std::shared_ptr<const CUnknownClass>> unknown_classes_;
    memory::Vector<std::shared_ptr<const CUnknownPropertySet>> unknown_property_sets_;
    void finalize_unknown_definitions(const Format& f, const Context& c) {
        detail::CUnknownPopulationBuilder::finalize(nodes_, f, c, unknown_classes_,
                                                   unknown_property_sets_);
    }

public:
    const auto& unknown_classes() const noexcept {
        return unknown_classes_;
    }
    const auto& unknown_property_sets() const noexcept {
        return unknown_property_sets_;
    }
    std::size_t size() const noexcept {
        return nodes_.size();
    }
    const std::string& identity(std::size_t i) const {
        return identities_.at(i);
    }
    ObjectIdentityEncoding identity_encoding() const noexcept {
        return encoding_;
    }
    std::string_view identity_format() const noexcept {
        return identity_format_;
    }
    CObject& at(std::size_t i) {
        return *nodes_.at(i);
    }
    const CObject& at(std::size_t i) const {
        return *nodes_.at(i);
    }
    CObject& root() {
        return at(0);
    }
    const CObject& root() const {
        return at(0);
    }
    std::shared_ptr<CObject> shared_at(std::size_t i) {
        return nodes_.at(i);
    }
    std::shared_ptr<const CObject> shared_at(std::size_t i) const {
        return nodes_.at(i);
    }
    std::shared_ptr<CObject> shared_root() {
        return shared_at(0);
    }
    std::shared_ptr<const CObject> shared_root() const {
        return shared_at(0);
    }
};
} // namespace lo6rs::serialization
