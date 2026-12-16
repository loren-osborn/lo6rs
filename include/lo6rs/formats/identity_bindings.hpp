/** @file
 * @brief Borrowed, transactionally updated direct-object identity bindings.
 */
#pragma once
#include <lo6rs/failure_reporting.hpp>
#include <lo6rs/formats/contracts.hpp>
#include <lo6rs/memory.hpp>
#include <functional>
#include <string_view>

namespace lo6rs::serialization {
/// Borrowed identities for a direct object operation. Bindings do not retain objects.
/// Tree and graph documents establish their own identity namespace.
class CSerializationBindings {
public:
    memory::UnorderedMap<const CObject*, std::string> m_objectIds;
    memory::UnorderedMap<std::string, CObject*> m_objects;
    memory::UnorderedMap<std::string, const CObject*> m_constObjects;
    std::function<std::string(const CObject&)> m_discoverObject;
    std::function<CObject*(std::string_view, const CClassInfo&)> m_resolveObject;

    [[nodiscard]] CResult<std::monostate> bindImpl(std::string id, CObject& obj,
                                                   CCallStackDebugContext& ctx) {
        return bindIdentity(std::move(id), obj, m_objects, ctx);
    }
    [[nodiscard]] CResult<std::monostate> bindImpl(std::string id, const CObject& obj,
                                                   CCallStackDebugContext& ctx) {
        return bindIdentity(std::move(id), obj, m_constObjects, ctx);
    }
    [[nodiscard]] CResult<std::monostate> tryBind(std::string id, CObject& obj) {
        CCallStackDebugContext context;
        return bindImpl(std::move(id), obj, context);
    }
    [[nodiscard]] CResult<std::monostate> tryBind(std::string id, const CObject& obj) {
        CCallStackDebugContext context;
        return bindImpl(std::move(id), obj, context);
    }
#if LO6RS_ENABLE_EXCEPTIONS
    /// @throwingoptin
    void bind(std::string id, CObject& obj) {
        CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
        (void)lo6rs::detail::take_fresh_success(
            bindIdentity(std::move(id), obj, m_objects, context));
    }
    /// @throwingoptin
    void bind(std::string id, const CObject& obj) {
        CCallStackDebugContext context(ErrorPropagation::THROW_EXCEPTION);
        (void)lo6rs::detail::take_fresh_success(
            bindIdentity(std::move(id), obj, m_constObjects, context));
    }
#endif
    bool empty() const noexcept {
        return m_objectIds.empty() && m_objects.empty() && m_constObjects.empty() &&
               !m_discoverObject && !m_resolveObject;
    }

private:
    template <class Object, class Map>
    CResult<std::monostate> bindIdentity(std::string id, Object& obj, Map& identities,
                                         CCallStackDebugContext& context) {
        CCallStackDebugContext::CFrame frame(context, {"bind object identity", {}, id});
        if (id.empty() || m_objects.contains(id) || m_constObjects.contains(id) ||
            m_objectIds.contains(&obj))
            LO6RS_FAIL(context, CError(ErrorCode::INVALID_OBJECT_IDENTITY,
                                       "duplicate or empty object identity"));
        auto [position, inserted] = identities.emplace(id, &obj);
        if (!inserted)
            std::terminate();
        // Protect the first insertion if allocating the reverse binding fails.
        // Destruction, not catch/rethrow, owns the rollback.
        struct CRollback {
            Map& m_map;
            typename Map::iterator m_position;
            bool m_bCommitted = false;
            ~CRollback() {
                if (!m_bCommitted)
                    m_map.erase(m_position);
            }
        } rollback{identities, position};
        if (!m_objectIds.emplace(&obj, std::move(id)).second)
            LO6RS_FAIL(context, CError(ErrorCode::INVALID_OBJECT_IDENTITY,
                                       "duplicate or empty object identity"));
        rollback.m_bCommitted = true;
        return std::monostate{};
    }
};
} // namespace lo6rs::serialization
