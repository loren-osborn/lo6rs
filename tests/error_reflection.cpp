#include <lo6rs/reflection/error_classes.hpp>
#include <lo6rs/tree.hpp>
#include <lo6rs/graph.hpp>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <type_traits>

using namespace lo6rs;
using namespace lo6rs::serialization;

namespace {
void check(bool condition_bool, const char* message_ptr) {
    if (!condition_bool) {
        std::cerr << message_ptr << '\n';
        std::abort();
    }
}
static_assert(std::derived_from<CError, CObject>);
static_assert(!std::derived_from<CError, std::exception>);
static_assert(std::derived_from<CInvalidBooleanError, CError>);

void verify(const CError& error, const CError& original) {
    check(error.code() == original.code() && std::string_view(error.what()) == original.what(),
          "lost diagnostic code or message");
    check(error.describe() == original.describe(), "lost captured or causal context");
    check(error.context() && error.context()->m_pInner &&
              error.context()->m_pInner->m_bytesConsumed == 3,
          "lost inner diagnostic frame");
    const auto* cause_ptr = object_cast<const CInvalidBooleanError>(error.cause());
    check(cause_ptr && cause_ptr->m_stored == 0xab &&
              &cause_ptr->GetClassInfo() == &CInvalidBooleanError::GetStaticClassInfo(),
          "lost derived cause identity or data");
}
} // namespace
int main() {
    // No explicit initialization is needed in this reflection-enabled program.
    std::istringstream empty;
    auto failure = tryReadBinaryScalar<int>(empty);
    check(failure.encounteredError(), "early failure unavailable");
    check(object_cast<const CError>(failure.getError()) == failure.getError(),
          "early diagnostic native identity unavailable");
    auto cause_ptr = std::make_shared<CInvalidBooleanError>(0xab);
    cause_ptr->addContext({"cause frame", 1});
    CError error(ErrorCode::INPUT_FAILURE, "outer failure", cause_ptr);
    error.addContext({"inner frame", 3, "payload", "Example"});
    error.addContext({"outer frame"});
    const auto before = class_registry().size();
    check(failure.getError()->GetClassInfo().isPublished() &&
              CErrorContext::GetStaticClassInfo().isPublished() &&
              CInvalidBooleanError::GetStaticClassInfo().isPublished(),
          "diagnostic metadata was not published at startup");
    check(class_registry().size() == before, "metadata query unexpectedly registered classes");
    enable_error_reflection();
    check(class_registry().size() == before, "repeated enable published classes");
    const auto& info = error.GetClassInfo();
    check(info.isA(CObject::GetStaticClassInfo()) && info.constructible(),
          "error is not a constructible reflected object");
    check(info.property("cause").type().referencedClass() == &info,
          "recursive class reference lost authoritative identity");
    check(failure.getError()->GetClassInfo().name().m_programmatic == "lo6rs::CError",
          "early diagnostic cannot be reflected later");
    initialize_error_reflection();
    const auto registered = class_registry().size();
    initialize_error_reflection();
    check(class_registry().size() == registered, "duplicate diagnostic registration");
    check(CErrorContext::GetStaticClassInfo().property("inner").type().referencedClass() ==
              &CErrorContext::GetStaticClassInfo(),
          "recursive context class lost identity");
    for (const auto* format_ptr : formats()) {
        if (serialization::detail::tree_headers(*format_ptr)) {
            std::stringstream tree;
            write_tree(tree, error, *format_ptr);
            auto restored_ptr = shared_object_cast<CError>(read_tree(tree, *format_ptr));
            check(bool(restored_ptr), "tree lost diagnostic root type");
            verify(*restored_ptr, error);
        }
        std::stringstream graph;
        write_graph(graph, error, *format_ptr);
        const auto restored_graph = read_graph(graph, *format_ptr);
        const auto* graph_ptr = object_cast<const CError>(&restored_graph.root());
        check(graph_ptr, "graph lost diagnostic root type");
        verify(*graph_ptr, error);
    }
    // A shared cause cannot be its own descendant. Reject before mutation.
    auto first_ptr = std::make_shared<CError>("first");
    auto second_ptr = std::make_shared<CError>(ErrorCode::INPUT_FAILURE, "second", first_ptr);
    CCallStackDebugContext ctx;
    const auto rejected_cause = info.property("cause").assignImpl(
        *first_ptr, memory::any(std::shared_ptr<const CError>(second_ptr)), ctx);
    check(rejected_cause.encounteredError() &&
              rejected_cause.getError()->code() == ErrorCode::CYCLIC_DIAGNOSTIC_CHAIN &&
              !first_ptr->cause(),
          "result-native cause validation lost diagnostic or mutated destination");
    const auto accepted_cause = info.property("cause").assignImpl(
        *second_ptr, memory::any(std::shared_ptr<const CError>{}), ctx);
    check(!accepted_cause.encounteredError() && !second_ptr->cause(),
          "valid cause clearing failed");
    second_ptr = std::make_shared<CError>(ErrorCode::INPUT_FAILURE, "second", first_ptr);
    bool rejected_bool = false;
    try {
        info.property("cause").set(*first_ptr, std::shared_ptr<const CError>(second_ptr));
    } catch (const std::invalid_argument&) {
        rejected_bool = true;
    }
    check(rejected_bool && !first_ptr->cause(), "cyclic cause was accepted");
    auto context_ptr = std::make_shared<CErrorContext>(CErrorFrame{"first"});
    const auto rejected_inner = CErrorContext::GetStaticClassInfo().property("inner").assignImpl(
        *context_ptr, memory::any(std::shared_ptr<const CErrorContext>(context_ptr)), ctx);
    check(rejected_inner.encounteredError() &&
              rejected_inner.getError()->code() == ErrorCode::CYCLIC_DIAGNOSTIC_CHAIN &&
              !context_ptr->m_pInner,
          "result-native context cycle validation failed");
    rejected_bool = false;
    try {
        CErrorContext::GetStaticClassInfo().property("inner").set(
            *context_ptr, std::shared_ptr<const CErrorContext>(context_ptr));
    } catch (const std::invalid_argument&) {
        rejected_bool = true;
    }
    check(rejected_bool && !context_ptr->m_pInner, "cyclic context was accepted");
}
