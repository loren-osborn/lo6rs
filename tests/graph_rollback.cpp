#include <lo6rs/lo6rs.hpp>
#include <iostream>

using namespace lo6rs;
using namespace lo6rs::serialization;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)

struct CRollbackNode : CObject {
    static inline int sm_living = 0;
    static inline int sm_failedRestores = 0;
    static inline bool sm_bBlockRestore = false;
    static inline bool sm_bBlockResultRestore = false;
    static inline bool sm_bRejectRead = false;
    static inline std::shared_ptr<const CError> sm_pReadFailure;
    static inline int sm_failedResultRestores = 0;
    static inline std::shared_ptr<const CError> sm_pFirstResultFailure;
    std::shared_ptr<CRollbackNode> m_pNext;
    int m_marker = 0;
    int m_resultMarker = 0;
    CRollbackNode() {
        ++sm_living;
    }
    ~CRollbackNode() override {
        --sm_living;
    }
    LO6RS_DECLARE_CLASS(CRollbackNode, CObject);
};
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CRollbackNode, CUnknownRollbackNode, "UnknownRollbackNode",
                                  "Unknown Rollback Node")
LO6RS_BEGIN_CLASS_NAMED(CRollbackNode, "RollbackNode", "Rollback Node")
LO6RS_PROPERTY_NAMED(m_pNext, "next", "Next", shared_object_type<CRollbackNode>());
builder_ptr->addManagedProperty(CName{"marker", "Marker"}, &CRollbackNode::m_marker,
                                integer_type<int>(), [](CRollbackNode& node, const int& value) {
                                    if (CRollbackNode::sm_bBlockRestore && node.m_marker == 1 &&
                                        value == 0) {
                                        ++CRollbackNode::sm_failedRestores;
                                        throw std::runtime_error("injected restoration failure");
                                    }
                                    node.m_marker = value;
                                });
builder_ptr->addManagedProperty(CName{"resultMarker", "Result Marker"}, &CRollbackNode::m_resultMarker,
                                integer_type<int>(), [](CRollbackNode& node, const int& value,
                                    CCallStackDebugContext& ctx) -> CResult<std::monostate> {
                                    if (CRollbackNode::sm_bRejectRead && value == 1) {
                                        CResult<std::monostate> failure = lo6rs::detail::prepare_failure(ctx,
                                            CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION, "injected body failure"));
                                        CRollbackNode::sm_pReadFailure = failure.shareError();
                                        return failure;
                                    }
                                    if (CRollbackNode::sm_bBlockResultRestore && node.m_resultMarker == 1 &&
                                        value == 0) {
                                        ++CRollbackNode::sm_failedResultRestores;
                                        CResult<std::monostate> failure = lo6rs::detail::prepare_failure(ctx,
                                            CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "injected result restoration failure"));
                                        if (!CRollbackNode::sm_pFirstResultFailure)
                                            CRollbackNode::sm_pFirstResultFailure = failure.shareError();
                                        return failure;
                                    }
                                    node.m_resultMarker = value;
                                    return std::monostate{};
                                });
LO6RS_END_CLASS()

template <class Operation> static void rejects_reference(Operation&& operation) {
    try {
        operation();
    } catch (const CLegacyException&) {
        return;
    }
    throw std::runtime_error("invalid reference accepted");
}

// Direct bindings and document-local edge services have different ownership
// contracts. Verify both using the same reflected target and native codec.
template <class F> static void check_reference_services() {
    using Codec = CCodec<std::shared_ptr<CRollbackNode>, F>;
    auto target_ptr = std::make_shared<CRollbackNode>();
    CRollbackNode stack;
    CUnknownObject incompatible;
    CContext context;
    int discoveries = 0;
    int resolutions = 0;
    context.bindings().m_discoverObject = [&](const CObject& object) {
        LO6RS_TEST_CHECK(&object == target_ptr.get());
        ++discoveries;
        return std::string("17");
    };
    context.bindings().m_resolveObject = [&](std::string_view id,
                                             const CClassInfo& expected) -> CObject* {
        LO6RS_TEST_CHECK(&expected == &CRollbackNode::GetStaticClassInfo());
        ++resolutions;
        if (id == "17")
            return target_ptr.get();
        if (id == "18")
            return &stack;
        if (id == "19")
            return &incompatible;
        return nullptr;
    };
    auto token = [&](const std::string& id) {
        std::stringstream bytes;
        lo6rs::serialization::detail::write_object_identity<F>(bytes, id, context);
        return bytes;
    };
    std::stringstream discovered;
    Codec::write(discovered, target_ptr, context);
    LO6RS_TEST_CHECK(discoveries == 1 && discovered.str() == token("17").str());
    auto restored_ptr = Codec::read(discovered, context);
    LO6RS_TEST_CHECK(restored_ptr == target_ptr && resolutions == 1 &&
                     !restored_ptr.owner_before(target_ptr) &&
                     !target_ptr.owner_before(restored_ptr));
    for (const auto* id : {"18", "19", "20"}) {
        auto input = token(id);
        rejects_reference([&] { (void)Codec::read(input, context); });
    }
    LO6RS_TEST_CHECK(resolutions == 4);
    auto null_input = token("");
    LO6RS_TEST_CHECK(!Codec::read(null_input, context) && resolutions == 4);
    std::stringstream null_output;
    Codec::write(null_output, {}, context);
    LO6RS_TEST_CHECK(null_output.str() == token("").str() && discoveries == 1);

    // Explicit bindings take precedence over both discovery and resolution.
    context.bind("21", *target_ptr);
    std::stringstream bound;
    Codec::write(bound, target_ptr, context);
    LO6RS_TEST_CHECK(bound.str() == token("21").str() && discoveries == 1);
    LO6RS_TEST_CHECK(Codec::read(bound, context) == target_ptr && resolutions == 4);
    CContext unbound;
    std::ostringstream rejected;
    rejects_reference([&] { Codec::write(rejected, target_ptr, unbound); });
    unbound.bindings().m_discoverObject = [](const CObject&) { return std::string{}; };
    rejects_reference([&] { Codec::write(rejected, target_ptr, unbound); });
    LO6RS_TEST_CHECK(rejected.str().empty());
    auto missing = token("17");
    rejects_reference([&] { (void)Codec::read(missing, unbound); });

    // A representation may return an identity or write the entire edge itself.
    CContext document;
    lo6rs::serialization::detail::context_execution(document).m_writeObjectEdge =
        [&](std::ostream&, CObjectWriteEdge edge, const CContext&) {
            LO6RS_TEST_CHECK(edge.m_pObject == target_ptr.get() &&
                             edge.m_kind == ObjectEdgeKind::SHARED &&
                             &edge.m_pDeclaredClass() == &CRollbackNode::GetStaticClassInfo());
            return std::optional<std::string>{"17"};
        };
    std::stringstream edge;
    Codec::write(edge, target_ptr, document);
    LO6RS_TEST_CHECK(edge.str() == token("17").str());
    lo6rs::serialization::detail::context_execution(document).m_readObjectEdge =
        [&](std::istream& in, CObjectReadEdge request,
            const CContext& active) -> std::shared_ptr<CObject> {
        LO6RS_TEST_CHECK(request.m_kind == ObjectEdgeKind::SHARED &&
                         &request.m_pDeclaredClass() == &CRollbackNode::GetStaticClassInfo() &&
                         &request.m_pCodecFormat() == &format<F>() &&
                         request.m_pReadIdentity(in, active) == "17");
        return target_ptr;
    };
    LO6RS_TEST_CHECK(Codec::read(edge, document) == target_ptr);
    lo6rs::serialization::detail::context_execution(document).m_writeObjectEdge =
        [](std::ostream& out, CObjectWriteEdge, const CContext&) -> std::optional<std::string> {
        out.put('!');
        return std::nullopt;
    };
    std::stringstream complete;
    Codec::write(complete, target_ptr, document);
    LO6RS_TEST_CHECK(complete.str() == "!");
    lo6rs::serialization::detail::context_execution(document).m_writeObjectEdge =
        [](std::ostream&, CObjectWriteEdge, const CContext&) {
            return std::optional<std::string>{""};
        };
    rejects_reference([&] { Codec::write(rejected, target_ptr, document); });
    LO6RS_TEST_CHECK(rejected.str().empty());
    Codec::write(rejected, {}, document);
    LO6RS_TEST_CHECK(rejected.str() == token("").str());
    lo6rs::serialization::detail::context_execution(document).m_readObjectEdge =
        [](std::istream&, CObjectReadEdge, const CContext&) {
            return std::make_shared<CUnknownObject>();
        };
    rejects_reference([&] { (void)Codec::read(complete, document); });
    lo6rs::serialization::detail::context_execution(document).m_readObjectEdge =
        [](std::istream&, CObjectReadEdge, const CContext&) -> std::shared_ptr<CObject> {
        return {};
    };
    LO6RS_TEST_CHECK(!Codec::read(complete, document));
    // The alternative identity reader owns the physical syntax, not resolution.
    lo6rs::serialization::detail::context_execution(context).m_readGraphReference =
        [](std::istream& in, const CContext&) {
            LO6RS_TEST_CHECK(in.get() == '!');
            return std::string("17");
        };
    std::istringstream custom("!?");
    LO6RS_TEST_CHECK(Codec::read(custom, context) == target_ptr && custom.get() == '?' &&
                     resolutions == 5);
}

// Borrowed edges need no shared owner; weak edges must not extend lifetime.
template <class F> static void check_nonowning_reference_services() {
    using Borrowed = CCodec<CRollbackNode*, F>;
    using ConstBorrowed = CCodec<const CRollbackNode*, F>;
    using Weak = CCodec<std::weak_ptr<CRollbackNode>, F>;
    using ConstWeak = CCodec<std::weak_ptr<const CRollbackNode>, F>;
    auto target_ptr = std::make_shared<CRollbackNode>();
    CRollbackNode stack;
    CContext context;
    context.bind("11", stack);
    context.bind("12", std::as_const(*target_ptr));
    auto token = [&](const std::string& id) {
        std::stringstream bytes;
        lo6rs::serialization::detail::write_object_identity<F>(bytes, id, context);
        return bytes;
    };
    std::stringstream borrowed;
    Borrowed::write(borrowed, &stack, context);
    LO6RS_TEST_CHECK(borrowed.str() == token("11").str() &&
                     Borrowed::read(borrowed, context) == &stack);
    auto readonly = token("12");
    LO6RS_TEST_CHECK(ConstBorrowed::read(readonly, context) == target_ptr.get());
    auto mutable_input = token("12");
    rejects_reference([&] { (void)Borrowed::read(mutable_input, context); });
    auto missing_owner = token("11");
    rejects_reference([&] { (void)Weak::read(missing_owner, context); });
    auto const_input = token("12");
    auto const_weak = ConstWeak::read(const_input, context);
    LO6RS_TEST_CHECK(const_weak.lock() == target_ptr);
    LO6RS_TEST_CHECK(target_ptr.use_count() == 1);

    CContext document;
    ObjectEdgeKind observed = ObjectEdgeKind::SHARED;
    int writes = 0;
    lo6rs::serialization::detail::context_execution(document).m_writeObjectEdge =
        [&](std::ostream&, CObjectWriteEdge edge, const CContext&) {
            observed = edge.m_kind;
            ++writes;
            LO6RS_TEST_CHECK(&edge.m_pDeclaredClass() == &CRollbackNode::GetStaticClassInfo());
            LO6RS_TEST_CHECK(!edge.m_pObject || edge.m_pObject == target_ptr.get());
            return std::optional<std::string>{edge.m_pObject ? "12" : ""};
        };
    lo6rs::serialization::detail::context_execution(document).m_readObjectEdge =
        [&](std::istream& in, CObjectReadEdge edge,
            const CContext& active) -> std::shared_ptr<CObject> {
        observed = edge.m_kind;
        LO6RS_TEST_CHECK(&edge.m_pDeclaredClass() == &CRollbackNode::GetStaticClassInfo());
        const auto id = edge.m_pReadIdentity(in, active);
        if (id == "12")
            return target_ptr;
        if (id.empty())
            return {};
        return std::make_shared<CUnknownObject>();
    };
    std::stringstream edge;
    Borrowed::write(edge, target_ptr.get(), document);
    LO6RS_TEST_CHECK(observed == ObjectEdgeKind::BORROWED && writes == 1 &&
                     edge.str() == token("12").str());
    LO6RS_TEST_CHECK(Borrowed::read(edge, document) == target_ptr.get() &&
                     observed == ObjectEdgeKind::BORROWED && target_ptr.use_count() == 1);
    std::weak_ptr<CRollbackNode> weak = target_ptr;
    std::stringstream weak_edge;
    Weak::write(weak_edge, weak, document);
    LO6RS_TEST_CHECK(observed == ObjectEdgeKind::WEAK && writes == 2 &&
                     weak_edge.str() == token("12").str());
    auto recovered = Weak::read(weak_edge, document);
    LO6RS_TEST_CHECK(observed == ObjectEdgeKind::WEAK && recovered.lock() == target_ptr &&
                     !recovered.owner_before(weak) && !weak.owner_before(recovered));
    LO6RS_TEST_CHECK(target_ptr.use_count() == 1);
    auto bad_raw = token("13");
    rejects_reference([&] { (void)Borrowed::read(bad_raw, document); });
    auto bad_weak = token("13");
    rejects_reference([&] { (void)Weak::read(bad_weak, document); });
    auto null_raw = token("");
    LO6RS_TEST_CHECK(Borrowed::read(null_raw, document) == nullptr);
    target_ptr.reset();
    LO6RS_TEST_CHECK(weak.expired() && recovered.expired() && const_weak.expired());
    std::stringstream expired;
    Weak::write(expired, weak, document);
    LO6RS_TEST_CHECK(observed == ObjectEdgeKind::WEAK && writes == 3 &&
                     expired.str() == token("").str() && Weak::read(expired, document).expired());
}

// A direct body transaction must restore independent properties and retained
// state even when one of its managed restoration callbacks fails.
static void check_direct_rollback() {
    for (int mode : {0, 1, 2, 3}) {
        CRollbackNode source, target;
        source.m_marker = source.m_resultMarker = 1;
        auto previous = std::make_unique<CGenericData>();
        previous->m_format = format<CLegacyText>().m_id;
        previous->m_properties.emplace_back("prior", CGenericValue{});
        target.replaceGenericData(std::move(previous));
        std::stringstream bytes;
        write_object(bytes, source, format<CLegacyText>());
        CRollbackNode::sm_bBlockRestore = (mode & 1) != 0;
        CRollbackNode::sm_bBlockResultRestore = (mode & 2) != 0;
        CRollbackNode::sm_failedRestores = CRollbackNode::sm_failedResultRestores = 0;
        CRollbackNode::sm_pFirstResultFailure.reset();
        bool rejected = false;
        try {
            lo6rs::serialization::detail::read_object_checked(bytes, target,
                format<CLegacyText>(), {}, {}, [] { throw CLegacyException("reject publication"); });
        } catch (const CLegacyException& error) {
            rejected = true;
            LO6RS_TEST_CHECK(std::string_view(error.what()).find(mode ? "rollback failed" : "reject publication") != std::string_view::npos);
        }
        LO6RS_TEST_CHECK(rejected && target.m_marker == ((mode & 1) ? 1 : 0) &&
            target.m_resultMarker == ((mode & 2) ? 1 : 0));
        LO6RS_TEST_CHECK(CRollbackNode::sm_failedRestores == ((mode & 1) ? 1 : 0) &&
            CRollbackNode::sm_failedResultRestores == ((mode & 2) ? 1 : 0));
        LO6RS_TEST_CHECK(target.genericData() && target.genericProperties().size() == 1 &&
            target.genericProperties()[0].m_key == "prior");
    }
    CRollbackNode::sm_bBlockRestore = CRollbackNode::sm_bBlockResultRestore = false;
    CRollbackNode::sm_pFirstResultFailure.reset();
}

int main() try {
    check_direct_rollback();
    check_reference_services<CText>();
    check_reference_services<CBinary>();
    check_reference_services<CWire>();
    check_nonowning_reference_services<CText>();
    check_nonowning_reference_services<CBinary>();
    check_nonowning_reference_services<CWire>();
    LO6RS_TEST_CHECK(CRollbackNode::sm_living == 0);
    std::string bytes;
    {
        auto a_ptr = std::make_shared<CRollbackNode>();
        auto b_ptr = std::make_shared<CRollbackNode>();
        a_ptr->m_pNext = b_ptr;
        b_ptr->m_pNext = a_ptr;
        a_ptr->m_marker = b_ptr->m_marker = 1;
        a_ptr->m_resultMarker = b_ptr->m_resultMarker = 1;
        std::ostringstream out;
        write_graph(out, *a_ptr, format<CLegacyText>());
        bytes = out.str();
        b_ptr->m_pNext.reset();
    }
    LO6RS_TEST_CHECK(CRollbackNode::sm_living == 0);
    {
        std::istringstream in(bytes);
        auto graph = read_graph(in, format<CLegacyText>());
        auto* a_ptr = object_cast<CRollbackNode>(&graph.root());
        LO6RS_TEST_CHECK(a_ptr);
        auto& a = *a_ptr;
        LO6RS_TEST_CHECK(a.m_pNext->m_pNext.get() == &a && a.m_marker == 1 &&
                         a.m_pNext->m_marker == 1);
        a.m_pNext->m_pNext.reset();
    }
    LO6RS_TEST_CHECK(CRollbackNode::sm_living == 0);
    // Exercise native reconstruction of the actual graph transaction, without
    // converting a reported result to an exception at the outer entry point.
    {
        const CContext options;
        const auto& f = format<CLegacyText>();
        const auto plan = serialization::detail::graph_plan(f, options);
        CCallStackDebugContext ctx;
        std::istringstream input(bytes);
        auto result = serialization::detail::CGraphReadSession::reconstructImpl(
            input, f, options, plan, ctx);
        LO6RS_TEST_CHECK(result.hasValue() && result.value().size() == 2);
        auto graph = lo6rs::detail::take_fresh_success(std::move(result));
        auto& node = static_cast<CRollbackNode&>(graph.root());
        LO6RS_TEST_CHECK(node.m_pNext->m_pNext.get() == &node);
        node.m_pNext->m_pNext.reset();
        std::istringstream invalid;
        invalid.setstate(std::ios::failbit);
        const auto failed = serialization::detail::CGraphReadSession::reconstructImpl(
            invalid, f, options, plan, ctx);
        LO6RS_TEST_CHECK(failed.encounteredError() && failed.getError()->code() == ErrorCode::INPUT_FAILURE);
    }
    LO6RS_TEST_CHECK(CRollbackNode::sm_living == 0);
    // A result-native setter failure travels through the actual body reader
    // and graph rollback, retaining the original diagnostic and node identity.
    CRollbackNode::sm_bRejectRead = true;
    bool rejected_body = false;
    try {
        std::istringstream in(bytes);
        (void)read_graph(in, format<CLegacyText>());
    } catch (const CLegacyException& error) {
        rejected_body = true;
        LO6RS_TEST_CHECK(error.shareError() == CRollbackNode::sm_pReadFailure &&
            error.code() == ErrorCode::INVALID_DOCUMENT_CONSTRUCTION && error.context() &&
            error.context()->m_operation == "read graph body" && error.context()->m_fieldName == "1" &&
            error.context()->m_pInner && error.context()->m_pInner->m_operation == "read reflected object");
    }
    {
        const CContext options;
        const auto& f = format<CLegacyText>();
        CCallStackDebugContext ctx;
        std::istringstream input(bytes);
        const auto failed = serialization::detail::CGraphReadSession::reconstructImpl(
            input, f, options, serialization::detail::graph_plan(f, options), ctx);
        LO6RS_TEST_CHECK(failed.encounteredError() &&
            failed.shareError() == CRollbackNode::sm_pReadFailure &&
            failed.context() && failed.context()->m_operation == "read graph body");
        LO6RS_TEST_CHECK(CRollbackNode::sm_living == 0);
    }
    CRollbackNode::sm_bRejectRead = false;
    CRollbackNode::sm_pReadFailure.reset();
    LO6RS_TEST_CHECK(rejected_body && CRollbackNode::sm_living == 0);
    // Fail the outer graph close after both bodies acquired owning edges.
    auto end = bytes.find_last_not_of(" \t\r\n");
    LO6RS_TEST_CHECK(end != std::string::npos && bytes[end] == '}');
    bytes.erase(end);
    {
        const CContext options;
        const auto& f = format<CLegacyText>();
        CCallStackDebugContext ctx;
        CRollbackNode::sm_bBlockResultRestore = true;
        CRollbackNode::sm_failedResultRestores = 0;
        std::istringstream input(bytes);
        const auto failed = serialization::detail::CGraphReadSession::reconstructImpl(
            input, f, options, serialization::detail::graph_plan(f, options), ctx);
        LO6RS_TEST_CHECK(failed.encounteredError() && failed.getError()->cause() &&
            failed.describeError().find("graph rollback failed") != std::string::npos &&
            failed.describeError().find("injected result restoration failure") != std::string::npos);
        LO6RS_TEST_CHECK(CRollbackNode::sm_failedResultRestores == 2 && CRollbackNode::sm_living == 0);
        CRollbackNode::sm_bBlockResultRestore = false;
    }
    for (int mode : {0, 1, 2, 3}) {
        const bool fail_restore_bool = (mode & 1) != 0;
        const bool fail_result_bool = (mode & 2) != 0;
        CRollbackNode::sm_bBlockRestore = fail_restore_bool;
        CRollbackNode::sm_bBlockResultRestore = fail_result_bool;
        CRollbackNode::sm_failedRestores = 0;
        CRollbackNode::sm_failedResultRestores = 0;
        CRollbackNode::sm_pFirstResultFailure.reset();
        bool rejected_bool = false;
        try {
            std::istringstream in(bytes);
            (void)read_graph(in, format<CLegacyText>());
        } catch (const CLegacyException& e) {
            rejected_bool = true;
            if (!mode) {
                LO6RS_TEST_CHECK(e.context() && e.context()->m_operation == "finish graph document");
            }
            if (fail_result_bool) {
                LO6RS_TEST_CHECK(e.shareError()->shareCause() == CRollbackNode::sm_pFirstResultFailure);
                LO6RS_TEST_CHECK(e.shareError()->cause()->code() == ErrorCode::PROPERTY_RANGE_VIOLATION);
                LO6RS_TEST_CHECK(std::string_view(e.what()).find("rollback graph population") != std::string_view::npos);
            }
            if (fail_restore_bool || fail_result_bool) {
                LO6RS_TEST_CHECK(std::string_view(e.what()).find("graph rollback failed") !=
                                 std::string_view::npos);
                bool nested_bool = false;
                // Catch the nested base directly, without compiler RTTI.
                const auto compound = std::current_exception();
                try {
                    std::rethrow_exception(compound);
                } catch (const std::nested_exception& nested) {
                    try {
                        nested.rethrow_nested();
                    } catch (const CLegacyException&) {
                        nested_bool = true;
                    }
                }
                LO6RS_TEST_CHECK(nested_bool);
            }
        }
        LO6RS_TEST_CHECK(rejected_bool && CRollbackNode::sm_living == 0);
        LO6RS_TEST_CHECK(CRollbackNode::sm_failedRestores == (fail_restore_bool ? 2 : 0));
        LO6RS_TEST_CHECK(CRollbackNode::sm_failedResultRestores == (fail_result_bool ? 2 : 0));
    }
    std::cout << "graph rollback PASS\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
