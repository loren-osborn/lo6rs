/** @file
 * @brief Ordered Wire sessions with explicitly selected synchronization strategies.
 */
#pragma once
#include <lo6rs/stream/wire_session.hpp>
#include <lo6rs/stream/wire_reconciliation_dictionaries.hpp>

namespace lo6rs::serialization {
namespace wire_detail {
// Typed name-only endpoints constrain every initial and final snapshot.
template <class Endpoint, bool Resource> class CNamedReconciliationEndpoint : public Endpoint {
    static CWireReconciliationContract contract(std::string scope,
                                                std::shared_ptr<const CStreamDigest> digest_ptr,
                                                CReconciliationLimits limits,
                                                const CContext& context) {
        return {std::move(scope), std::move(digest_ptr), limits,
                [count = context.limits().m_maxCollection,
                 size = context.limits().m_maxString](const auto& entries) {
                    if (entries.size() > count)
                        throw CLegacyException("reconciled name count exceeded");
                    for (const auto& entry : entries)
                        if (!entry.m_value.empty() || entry.m_key.size() > size ||
                            (Resource && entry.m_key.empty()))
                            throw CLegacyException("invalid reconciled name entry");
                }};
    }

public:
    CNamedReconciliationEndpoint(std::string scope, std::shared_ptr<const CStreamDigest> digest_ptr,
                                 const memory::Vector<std::string>& names,
                                 CReconciliationLimits limits = {}, const CContext& context = {})
        : Endpoint(contract(std::move(scope), std::move(digest_ptr), limits, context),
                   reconciliation_string_entries(names)) {}
};
template <class Endpoint> class CClassReconciliationEndpoint : public Endpoint {
public:
    CClassReconciliationEndpoint(std::string scope, std::shared_ptr<const CStreamDigest> digest_ptr,
                                 const memory::Vector<CBinaryClassLayout>& layouts,
                                 CReconciliationLimits limits = {}, const CContext& context = {})
        : Endpoint(class_reconciliation_contract(std::move(scope), std::move(digest_ptr), limits,
                                                 context),
                   reconciliation_class_entries(layouts, context)) {}
};
} // namespace wire_detail
using CWireReconciledStringAuthority =
    wire_detail::CNamedReconciliationEndpoint<CWireReconciliationAuthority, false>;
using CWireReconciledStringReceiver =
    wire_detail::CNamedReconciliationEndpoint<CWireReconciliationReceiver, false>;
using CWireReconciledClassAuthority =
    wire_detail::CClassReconciliationEndpoint<CWireReconciliationAuthority>;
using CWireReconciledClassReceiver =
    wire_detail::CClassReconciliationEndpoint<CWireReconciliationReceiver>;
using CWireReconciledResourceAuthority =
    wire_detail::CNamedReconciliationEndpoint<CWireReconciliationAuthority, true>;
using CWireReconciledResourceReceiver =
    wire_detail::CNamedReconciliationEndpoint<CWireReconciliationReceiver, true>;
/// One event from either synchronization strategy. Selection is fixed by the host.
using CWireMixedEvent =
    std::variant<CWireDictionaryToken, CWireDictionaryReply, CWireDictionaryTransfer,
                 CWireDictionaryConfirmation, CWireReconciliationBatch, CWireReconciliationReply,
                 CWireReconciliationPatch>;
namespace wire_detail {
template <class FullString, class FullClass, class ReconString, class ReconClass,
          class ReconResource>
class CMixedSubjects
    : public COrderedSubjects<FullString, FullClass, ReconString, ReconClass, ReconResource> {
    using Base = COrderedSubjects<FullString, FullClass, ReconString, ReconClass, ReconResource>;

protected:
    using Base::Base;

public:
    using ReconciledString = ReconString;
    using ReconciledClass = ReconClass;
    using ReconciledResource = ReconResource;
};
} // namespace wire_detail
/** One fixed ordered list of full-replacement or reconciliation prerequisites.
 * Fresh subjects are handed over for exclusive synchronous use. No received
 * message can change the subject order, roles or strategy. On failure discard
 * the session and endpoints; there is no implicit retry or fallback.
 */
class CWireMixedAuthority : public wire_detail::CMixedSubjects<
                                CWireStringDictionaryAuthority, CWireClassDictionaryAuthority,
                                CWireReconciledStringAuthority, CWireReconciledClassAuthority,
                                CWireReconciledResourceAuthority> {
    using Base =
        wire_detail::CMixedSubjects<CWireStringDictionaryAuthority, CWireClassDictionaryAuthority,
                                    CWireReconciledStringAuthority, CWireReconciledClassAuthority,
                                    CWireReconciledResourceAuthority>;

public:
    explicit CWireMixedAuthority(Subjects subjects, const CContext& limits = {})
        : Base(std::move(subjects), limits) {}
    CWireMixedEvent offer() {
        return current([](auto& endpoint) { return endpoint.offer(); });
    }
    /// Returns the next authority event, or no event when this subject agrees.
    std::optional<CWireMixedEvent> receive(const CWireMixedEvent& message) {
        auto result = current([&](auto& endpoint) -> std::optional<CWireMixedEvent> {
            using T = std::decay_t<decltype(endpoint)>;
            if constexpr (std::is_base_of_v<CWireReconciliationAuthority, T>) {
                if (const auto* reply = std::get_if<CWireDictionaryReply>(&message))
                    endpoint.start(*reply);
                else if (const auto* refinement = std::get_if<CWireReconciliationReply>(&message))
                    endpoint.receive(*refinement);
                else if (const auto* confirmation =
                             std::get_if<CWireDictionaryConfirmation>(&message))
                    endpoint.confirm(confirmation->m_token);
                else
                    throw CLegacyException("unexpected reconciliation response");
                if (endpoint.ready())
                    return std::nullopt;
                if (endpoint.hasQueries())
                    return CWireMixedEvent(endpoint.nextBatch());
                return CWireMixedEvent(endpoint.patch());
            } else {
                if (const auto* reply = std::get_if<CWireDictionaryReply>(&message)) {
                    auto transfer = endpoint.respond(*reply);
                    if (transfer)
                        return CWireMixedEvent(std::move(*transfer));
                    return std::nullopt;
                }
                if (const auto* confirmation = std::get_if<CWireDictionaryConfirmation>(&message)) {
                    endpoint.confirm(*confirmation);
                    return std::nullopt;
                }
                throw CLegacyException("unexpected full-transfer response");
            }
        });
        advanceIfReady();
        return result;
    }
};
/// Receiver follows the same explicitly selected subject list and strategies.
class CWireMixedReceiver : public wire_detail::CMixedSubjects<
                               CWireStringDictionaryReceiver, CWireClassDictionaryReceiver,
                               CWireReconciledStringReceiver, CWireReconciledClassReceiver,
                               CWireReconciledResourceReceiver> {
    using Base =
        wire_detail::CMixedSubjects<CWireStringDictionaryReceiver, CWireClassDictionaryReceiver,
                                    CWireReconciledStringReceiver, CWireReconciledClassReceiver,
                                    CWireReconciledResourceReceiver>;

public:
    explicit CWireMixedReceiver(Subjects subjects, const CContext& limits = {})
        : Base(std::move(subjects), limits) {}
    CWireMixedEvent receive(const CWireMixedEvent& message) {
        auto result = current([&](auto& endpoint) -> CWireMixedEvent {
            if (const auto* token = std::get_if<CWireDictionaryToken>(&message))
                return endpoint.answer(*token);
            using T = std::decay_t<decltype(endpoint)>;
            if constexpr (std::is_base_of_v<CWireReconciliationReceiver, T>) {
                if (const auto* batch = std::get_if<CWireReconciliationBatch>(&message))
                    return endpoint.answer(*batch);
                if (const auto* patch = std::get_if<CWireReconciliationPatch>(&message))
                    return CWireDictionaryConfirmation{endpoint.accept(*patch)};
            } else {
                if (const auto* transfer = std::get_if<CWireDictionaryTransfer>(&message))
                    return endpoint.accept(*transfer);
            }
            throw CLegacyException("unexpected mixed Wire request");
        });
        advanceIfReady();
        return result;
    }
};
namespace wire_detail {
template <class Session>
concept MixedSession =
    std::is_same_v<Session, CWireMixedAuthority> || std::is_same_v<Session, CWireMixedReceiver>;
template <class Session, class Provider>
auto gateMixedProvider(std::shared_ptr<Session> session_ptr, Provider provider) {
    return [session_ptr = std::move(session_ptr),
            provider = std::move(provider)](const CContext& c) -> decltype(provider(c)) {
        if (!session_ptr->ready())
            return std::nullopt;
        return provider(c);
    };
}
} // namespace wire_detail
/// The selected strategy is determined by the typed subject, not by a message.
template <wire_detail::MixedSession Session>
CExternalStringDictionaryProvider
session_string_dictionary_provider(std::shared_ptr<Session> session_ptr, std::string_view scope) {
    if (!session_ptr)
        throw CLegacyException("missing mixed Wire session");
    CExternalStringDictionaryProvider provider;
    if (auto ptr = session_ptr->template findIf<typename Session::String>(scope))
        provider = wire_detail::provider<std::string>(ptr);
    else
        provider = reconciled_string_dictionary_provider(
            session_ptr->template find<typename Session::ReconciledString>(scope));
    return wire_detail::gateMixedProvider(std::move(session_ptr), std::move(provider));
}
/// Supply complete parent-first layouts only when every subject agrees.
template <wire_detail::MixedSession Session>
CExternalClassDictionaryProvider
session_class_dictionary_provider(std::shared_ptr<Session> session_ptr, std::string_view scope) {
    if (!session_ptr)
        throw CLegacyException("missing mixed Wire session");
    CExternalClassDictionaryProvider provider;
    if (auto ptr = session_ptr->template findIf<typename Session::Class>(scope))
        provider = wire_detail::provider<CBinaryClassLayout>(ptr);
    else
        provider = reconciled_class_dictionary_provider(
            session_ptr->template find<typename Session::ReconciledClass>(scope));
    return wire_detail::gateMixedProvider(std::move(session_ptr), std::move(provider));
}
/// Supply agreed resource identities, without changing native slots or installing resources.
template <wire_detail::MixedSession Session>
ResourceMappingProvider session_resource_mapping_provider(std::shared_ptr<Session> session_ptr,
                                                          std::string_view scope) {
    if (!session_ptr)
        throw CLegacyException("missing mixed Wire session");
    auto provider = reconciled_resource_mapping_provider(
        session_ptr->template find<typename Session::ReconciledResource>(scope));
    return wire_detail::gateMixedProvider(std::move(session_ptr), std::move(provider));
}
} // namespace lo6rs::serialization
