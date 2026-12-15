#include <lo6rs/reflection.hpp>
#include <lo6rs/detail/object_traversal.hpp>
#include <iostream>
#include <utility>

namespace probe {
std::size_t outstanding();
void fail_after(std::size_t n);
void cancel_failure();
} // namespace probe

using namespace lo6rs;
using namespace lo6rs::serialization;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)

static_assert(!std::is_aggregate_v<CContext>);
struct CTestNode : CObject {
    const CClassInfo& GetClassInfo() const override {
        return CObject::GetStaticClassInfo();
    }
};

// A failed binding must leave both directions of the identity mapping intact.
// Sweep every allocation, not a particular implementation's node/bucket order.
template <class Object> void binding_failure_sweep(Object& target) {
    CTestNode existing, observer;
    bool succeeded_bool = false;
    std::size_t failures = 0;
    for (std::size_t n = 0; n < 32 && !succeeded_bool; ++n) {
        const auto before = probe::outstanding();
        {
            CContext c;
            c.bind("existing", existing);
            c.bind("observer", std::as_const(observer));
            auto check_existing = [&] {
                LO6RS_TEST_CHECK(c.bindings().m_objects.at("existing") == &existing);
                LO6RS_TEST_CHECK(c.bindings().m_constObjects.at("observer") == &observer);
                LO6RS_TEST_CHECK(c.bindings().m_objectIds.at(&existing) == "existing");
                LO6RS_TEST_CHECK(c.bindings().m_objectIds.at(&observer) == "observer");
            };
            auto check_target = [&] {
                check_existing();
                LO6RS_TEST_CHECK(c.bindings().m_objectIds.size() == 3 &&
                                 c.bindings().m_objectIds.at(&target) == "target");
                if constexpr (std::is_const_v<Object>) {
                    LO6RS_TEST_CHECK(c.bindings().m_objects.size() == 1 &&
                                     c.bindings().m_constObjects.size() == 2);
                    LO6RS_TEST_CHECK(c.bindings().m_constObjects.at("target") == &target);
                } else {
                    LO6RS_TEST_CHECK(c.bindings().m_objects.size() == 2 &&
                                     c.bindings().m_constObjects.size() == 1);
                    LO6RS_TEST_CHECK(c.bindings().m_objects.at("target") == &target);
                }
            };
            probe::fail_after(n);
            try {
                c.bind("target", target);
                probe::cancel_failure();
                check_target();
                succeeded_bool = true;
            } catch (const std::bad_alloc&) {
                probe::cancel_failure();
                ++failures;
                check_existing();
                LO6RS_TEST_CHECK(c.bindings().m_objects.size() == 1 &&
                                 c.bindings().m_constObjects.size() == 1 &&
                                 c.bindings().m_objectIds.size() == 2);
                LO6RS_TEST_CHECK(!c.bindings().m_objects.contains("target") &&
                                 !c.bindings().m_constObjects.contains("target") &&
                                 !c.bindings().m_objectIds.contains(&target));
                // In particular, a failure must not poison a later retry.
                c.bind("target", target);
                check_target();
            }
        }
        LO6RS_TEST_CHECK(probe::outstanding() == before);
    }
    LO6RS_TEST_CHECK(succeeded_bool && failures > 0);
}

static void invalid_bindings() {
    CTestNode a, b;
    CContext c;
    c.bind("a", a);
    auto reject = [&](std::string id, auto& obj) {
        bool rejected_bool = false;
        try {
            c.bind(std::move(id), obj);
        } catch (const CLegacyException&) {
            rejected_bool = true;
        }
        LO6RS_TEST_CHECK(rejected_bool);
        LO6RS_TEST_CHECK(c.bindings().m_objects.size() == 1 &&
                         c.bindings().m_constObjects.empty() &&
                         c.bindings().m_objectIds.size() == 1);
        LO6RS_TEST_CHECK(c.bindings().m_objects.at("a") == &a &&
                         c.bindings().m_objectIds.at(&a) == "a");
    };
    reject("", b);
    reject("", std::as_const(b));
    reject("a", b);
    reject("a", std::as_const(b));
    reject("b", a);
    reject("b", std::as_const(a));
}

// The shared traversal publishes a native address and an ordered graph node
// together. Failure of either allocation must permit a clean retry.
static void traversal_failure_sweep() {
    using namespace lo6rs::serialization::detail;
    CTestNode existing, target;
    bool succeeded_bool = false;
    std::size_t failures = 0;
    for (std::size_t n = 0; n < 32 && !succeeded_bool; ++n) {
        const auto before = probe::outstanding();
        {
            CObjectWriteTraversal graph(TraversalTopology::GRAPH);
            graph.retainIdentity(existing, "existing");
            LO6RS_TEST_CHECK(graph.beginDefinition(existing, 2));
            probe::fail_after(n);
            try {
                graph.retainIdentity(target, "target");
                probe::cancel_failure();
                succeeded_bool = true;
            } catch (const std::bad_alloc&) {
                probe::cancel_failure();
                ++failures;
                LO6RS_TEST_CHECK(graph.nodeCount() == 1 && &graph.node(0) == &existing);
                LO6RS_TEST_CHECK(graph.identity(0) == "existing");
                graph.retainIdentity(target, "target");
            }
            LO6RS_TEST_CHECK(graph.nodeCount() == 2 && &graph.node(1) == &target);
            LO6RS_TEST_CHECK(graph.identity(1) == "target" && graph.beginDefinition(target, 2));
            LO6RS_TEST_CHECK(!graph.beginDefinition(existing, 2));
        }
        LO6RS_TEST_CHECK(probe::outstanding() == before);
    }
    LO6RS_TEST_CHECK(succeeded_bool && failures > 0);
}

int main() {
    try {
        CTestNode target;
        binding_failure_sweep(target);
        binding_failure_sweep(std::as_const(target));
        invalid_bindings();
        traversal_failure_sweep();
        std::cout << "context and traversal identity publication failure sweeps passed\n";
    } catch (const std::exception& error) {
        probe::cancel_failure();
        std::cerr << error.what() << '\n';
        return 1;
    }
}
