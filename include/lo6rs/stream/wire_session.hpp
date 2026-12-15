/** @file
 * @brief Fixed ordered negotiation of multiple dictionary prerequisites.
 */
#pragma once
#include <lo6rs/stream/wire_class_dictionary.hpp>
#include <lo6rs/stream/wire_messages.hpp>
#include <set>

namespace lo6rs::serialization {
namespace wire_detail {
// The application supplies fresh endpoints and a fixed order. Once handed to
// a session they must not be driven independently, even through other owners.
template <class StringEndpoint, class ClassEndpoint, class... AdditionalEndpoints>
class COrderedSubjects {
public:
    using Subject = std::variant<std::shared_ptr<StringEndpoint>, std::shared_ptr<ClassEndpoint>,
                                 std::shared_ptr<AdditionalEndpoints>...>;
    using Subjects = memory::Vector<Subject>;

private:
    const Subjects m_subjects;
    std::size_t m_current = 0;

protected:
    explicit COrderedSubjects(Subjects subjects, const CContext& limits)
        : m_subjects(std::move(subjects)) {
        if (m_subjects.empty() || m_subjects.size() > limits.limits().m_maxCollection)
            throw CLegacyException("invalid Wire session subject count");
        std::set<std::string_view> scopes;
        for (const auto& subject : m_subjects)
            std::visit(
                [&](const auto& ptr) {
                    if (!ptr || !ptr->initial() || !scopes.insert(ptr->scope()).second)
                        throw CLegacyException("invalid or duplicate Wire session subject");
                },
                subject);
    }
    template <class F> auto current(F action) {
        if (ready())
            throw CLegacyException("Wire session agreement already established");
        return std::visit([&](const auto& ptr) { return action(*ptr); }, m_subjects[m_current]);
    }
    void advanceIfReady() {
        if (current([](const auto& endpoint) { return endpoint.ready(); }))
            ++m_current;
    }

public:
    using String = StringEndpoint;
    using Class = ClassEndpoint;
    COrderedSubjects(const COrderedSubjects&) = delete;
    COrderedSubjects& operator=(const COrderedSubjects&) = delete;
    bool ready() const noexcept {
        return m_current == m_subjects.size();
    }
    /// Optional typed lookup, without allowing independent mutation.
    template <class Endpoint> std::shared_ptr<const Endpoint> findIf(std::string_view scope) const {
        for (const auto& subject : m_subjects)
            if (const auto* ptr = std::get_if<std::shared_ptr<Endpoint>>(&subject);
                ptr && (*ptr)->scope() == scope)
                return *ptr;
        return {};
    }
    /// Require a typed subject.
    template <class Endpoint> std::shared_ptr<const Endpoint> find(std::string_view scope) const {
        auto ptr = findIf<Endpoint>(scope);
        if (!ptr)
            throw CLegacyException("missing or incompatible Wire session subject");
        return ptr;
    }
};
} // namespace wire_detail
/** One authority negotiates a fixed, ordered list of independent prerequisites.
 * Match skips a transfer; request and confirmation must finish before the next
 * offer. No received message can change the agreed subject list or order.
 */
class CWireNegotiationAuthority
    : public wire_detail::COrderedSubjects<CWireStringDictionaryAuthority,
                                           CWireClassDictionaryAuthority> {
    using Base = wire_detail::COrderedSubjects<CWireStringDictionaryAuthority,
                                               CWireClassDictionaryAuthority>;

public:
    explicit CWireNegotiationAuthority(Subjects subjects, const CContext& limits = {})
        : Base(std::move(subjects), limits) {}
    CWireDictionaryMessage offer() {
        return current([](auto& endpoint) { return endpoint.offer(); });
    }
    std::optional<CWireDictionaryMessage> receive(const CWireDictionaryMessage& message) {
        if (const auto* reply = std::get_if<CWireDictionaryReply>(&message)) {
            auto transfer = current([&](auto& endpoint) { return endpoint.respond(*reply); });
            advanceIfReady();
            if (transfer)
                return CWireDictionaryMessage(std::move(*transfer));
            return std::nullopt;
        }
        if (const auto* confirmation = std::get_if<CWireDictionaryConfirmation>(&message)) {
            current([&](auto& endpoint) {
                endpoint.confirm(*confirmation);
                return true;
            });
            advanceIfReady();
            return std::nullopt;
        }
        throw CLegacyException("unexpected receiver-originated Wire message");
    }
};
/// Receiver follows the same preselected order; rejects wrong direction/scope.
class CWireNegotiationReceiver
    : public wire_detail::COrderedSubjects<CWireStringDictionaryReceiver,
                                           CWireClassDictionaryReceiver> {
    using Base =
        wire_detail::COrderedSubjects<CWireStringDictionaryReceiver, CWireClassDictionaryReceiver>;

public:
    explicit CWireNegotiationReceiver(Subjects subjects, const CContext& limits = {})
        : Base(std::move(subjects), limits) {}
    CWireDictionaryMessage receive(const CWireDictionaryMessage& message) {
        if (const auto* offer = std::get_if<CWireDictionaryToken>(&message)) {
            auto reply = current([&](auto& endpoint) { return endpoint.answer(*offer); });
            advanceIfReady();
            return reply;
        }
        if (const auto* transfer = std::get_if<CWireDictionaryTransfer>(&message)) {
            auto confirmation = current([&](auto& endpoint) { return endpoint.accept(*transfer); });
            advanceIfReady();
            return confirmation;
        }
        throw CLegacyException("unexpected authority-originated Wire message");
    }
};
namespace wire_detail {
template <class Entry, class Endpoint, class Session>
std::function<std::optional<memory::Vector<Entry>>(const CContext&)>
sessionProvider(std::shared_ptr<Session> session_ptr, std::string_view scope) {
    if (!session_ptr)
        throw CLegacyException("missing Wire negotiation session");
    auto endpoint_ptr = session_ptr->template find<Endpoint>(scope);
    return [session_ptr = std::move(session_ptr), endpoint_ptr = std::move(endpoint_ptr)](
               const CContext&) -> std::optional<memory::Vector<Entry>> {
        if (!session_ptr->ready())
            return std::nullopt;
        return endpoint_ptr->mapping();
    };
}
} // namespace wire_detail
/// Supply the selected string mapping only after ALL session subjects agree.
template <class Session>
CExternalStringDictionaryProvider
session_string_dictionary_provider(std::shared_ptr<Session> session_ptr, std::string_view scope) {
    return wire_detail::sessionProvider<std::string, typename Session::String>(
        std::move(session_ptr), scope);
}
/// Supply the selected class mapping only after ALL session subjects agree.
template <class Session>
CExternalClassDictionaryProvider
session_class_dictionary_provider(std::shared_ptr<Session> session_ptr, std::string_view scope) {
    return wire_detail::sessionProvider<CBinaryClassLayout, typename Session::Class>(
        std::move(session_ptr), scope);
}
} // namespace lo6rs::serialization
