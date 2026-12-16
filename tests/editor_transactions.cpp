#include <lo6rs/editor.hpp>
#include <iostream>

namespace lo6rs_test_editor_transactions {

using namespace lo6rs;
using namespace lo6rs::editor;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define LO6RS_TEST_THROWS(...)                                                                     \
    do {                                                                                           \
        bool caught_bool = false;                                                                  \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                    \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                             \
    } while (false)
struct CTestNode : CObject {
    int m_x = 1;
    std::vector<int> m_values{2, 3};
    LO6RS_DECLARE_CLASS(CTestNode, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CTestNode, "Node", "Transaction Node")
LO6RS_PROPERTY_NAMED(m_x, "x", "X", integer_type<int>(0, 10));
LO6RS_PROPERTY_NAMED(m_values, "values", "Values", sequence_type<int>(integer_type<int>(0, 10)));
LO6RS_END_CLASS()
struct CControlled : CObject {
    int m_value = 1;
    bool m_bBlock = false;
    CSession* m_pReenter = nullptr;
    LO6RS_DECLARE_CLASS(CControlled, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CControlled, "Controlled", "Controlled")
builder_ptr->addManagedProperty(CName{"value", "Value"}, &CControlled::m_value,
                                integer_type<int>(0, 10), [](CControlled& owner, const int& next) {
                                    if (next != owner.m_value && owner.m_bBlock)
                                        throw std::runtime_error("blocked");
                                    if (next == 7 && owner.m_pReenter)
                                        owner.m_pReenter->clearHistory();
                                    owner.m_value = next;
                                });
LO6RS_END_CLASS()
struct CControlledResult : CObject {
    int m_value = 1;
    int m_rejectedValue = -1;
    bool m_bRejectRestore = false;
    std::shared_ptr<const CError> m_pRejected, m_pRestoreRejected;
    LO6RS_DECLARE_CLASS(CControlledResult, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CControlledResult, "ControlledResult", "Controlled Result")
builder_ptr->addManagedProperty(
    CName{"value", "Value"}, &CControlledResult::m_value, integer_type<int>(0, 10),
    [](CControlledResult& owner, const int& next,
       CCallStackDebugContext& ctx) -> CResult<std::monostate> {
        if (next == owner.m_rejectedValue || (next == 1 && owner.m_bRejectRestore)) {
            // A failing managed setter may already have modified the value.
            owner.m_value = 9;
            CResult<std::monostate> result =
                lo6rs::detail::prepare_failure(ctx, CError(ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
                                                           "injected editor setter failure"));
            (next == owner.m_rejectedValue ? owner.m_pRejected : owner.m_pRestoreRejected) =
                result.shareError();
            return result;
        }
        owner.m_value = next;
        return std::monostate{};
    });
LO6RS_END_CLASS()

static void native_change_results() {
    CControlledResult node;
    const auto& property = node.GetClassInfo().property("value");
    internal::CChange change{CObjectView(node), &property, 1, 5};
    CCallStackDebugContext ctx;
    CCallStackDebugContext::CFrame frame(ctx, {"editor test"});
    LO6RS_TEST_CHECK(property.supportsResultInteraction());
    const auto before = change.snapshotImpl(ctx);
    LO6RS_TEST_CHECK(before.m_result.hasValue() &&
                     memory::any_cast<int>(before.m_result.value()) == 1);
    LO6RS_TEST_CHECK(!change.applyImpl(change.m_after, change.m_before, false, ctx) &&
                     node.m_value == 5);
    LO6RS_TEST_CHECK(!change.applyImpl(change.m_before, change.m_after, true, ctx) &&
                     node.m_value == 1);
    node.m_rejectedValue = 5;
    const auto rejected = change.applyImpl(change.m_after, change.m_before, false, ctx);
    LO6RS_TEST_CHECK(rejected && node.m_value == 1 &&
                     rejected->m_status.shareError() == node.m_pRejected);
    LO6RS_TEST_CHECK(rejected->m_status.context() && !rejected->m_pRestoration &&
                     !rejected->m_pLegacy);
    node.m_bRejectRestore = true;
    const auto failed = change.applyImpl(change.m_after, change.m_before, false, ctx);
    LO6RS_TEST_CHECK(failed && failed->m_pPrimary && failed->m_pRestoration && node.m_value == 9);
    LO6RS_TEST_CHECK(failed->m_pPrimary->m_status.shareError() == node.m_pRejected);
    LO6RS_TEST_CHECK(failed->m_pRestoration->m_status.shareError() == node.m_pRestoreRejected);
    LO6RS_TEST_CHECK(failed->m_status.getError()->cause() == node.m_pRejected.get());
    node.m_rejectedValue = -1;
    node.m_bRejectRestore = false;
    LO6RS_TEST_CHECK(!change.applyImpl(change.m_after, change.m_before, false, ctx) &&
                     node.m_value == 5);
}
// A failed replay must not stop at the first failing restoration. Preserve
// the original native diagnostic and the separate restoration diagnostic.
static void replay_restoration_failure() {
    CControlledResult first, second;
    CTestNode third;
    CSession edit;
    edit.transaction([&](CSession& e) {
        e.select(first);
        e.edit("value", 5);
        e.select(second);
        e.edit("value", 6);
        e.select(third);
        e.edit("x", 7);
    });
    first.m_rejectedValue = 1;
    second.m_rejectedValue = 6;
    bool caught_bool = false;
    try {
        edit.undo();
    } catch (const internal::CEditRollbackException& error) {
        const auto& failure = error.failure();
        LO6RS_TEST_CHECK(failure.m_pPrimary && failure.m_pRestoration);
        LO6RS_TEST_CHECK(failure.m_pPrimary->m_status.shareError() == first.m_pRejected);
        LO6RS_TEST_CHECK(failure.m_pRestoration->m_status.shareError() == second.m_pRejected);
        LO6RS_TEST_CHECK(failure.m_status.context());
        caught_bool = true;
    }
    LO6RS_TEST_CHECK(caught_bool && first.m_value == 5 && second.m_value == 9 && third.m_x == 7);
    // The failed replay did not transfer the history entry.
    first.m_rejectedValue = second.m_rejectedValue = -1;
    second.m_value = 6;
    LO6RS_TEST_CHECK(edit.undo() && first.m_value == 1 && second.m_value == 1 && third.m_x == 1);
    LO6RS_TEST_CHECK(edit.redo() && first.m_value == 5 && second.m_value == 6 && third.m_x == 7);
}

static void grouped_restoration_failure() {
    for (auto retention : {HistoryRetention::RETAIN, HistoryRetention::DISCARD}) {
        CTestNode first, third;
        CControlledResult middle;
        CSession edit(retention);
        const auto original = std::make_exception_ptr(std::runtime_error("injected group failure"));
        bool caught_bool = false;
        try {
            edit.transaction([&](CSession& e) {
                e.select(first);
                e.edit("x", 5);
                e.select(middle);
                e.edit("value", 6);
                e.select(third);
                e.edit("x", 7);
                middle.m_bRejectRestore = true;
                std::rethrow_exception(original);
            });
        } catch (const internal::CEditRollbackException& error) {
            const auto& failure = error.failure();
            LO6RS_TEST_CHECK(failure.m_pPrimary && failure.m_pRestoration);
            LO6RS_TEST_CHECK(failure.m_pPrimary->m_pLegacy == original);
            LO6RS_TEST_CHECK(failure.m_pRestoration->m_status.shareError() ==
                             middle.m_pRestoreRejected);
            caught_bool = true;
        }
        LO6RS_TEST_CHECK(caught_bool && first.m_x == 1 && third.m_x == 1 && middle.m_value == 9);
        LO6RS_TEST_CHECK(!edit.undo() && !edit.redo());
        // A successful rollback must still rethrow the identical exception.
        caught_bool = false;
        try {
            edit.transaction([&](CSession& e) {
                e.select(first);
                e.edit("x", 2);
                std::rethrow_exception(original);
            });
        } catch (...) {
            LO6RS_TEST_CHECK(std::current_exception() == original);
            caught_bool = true;
        }
        LO6RS_TEST_CHECK(caught_bool && first.m_x == 1);
        edit.select(first);
        edit.edit("x", 3);
        LO6RS_TEST_CHECK(first.m_x == 3);
    }
}
// An editor can discard successful edits while still rolling back a failed
// group, including mixed native and opaque changes and repeated targets.
static void without_history() {
    CTestNode a, b;
    CSession edit(HistoryRetention::DISCARD);
    edit.select(a);
    edit.edit("x", 2);
    LO6RS_TEST_CHECK(a.m_x == 2 && !edit.undo() && !edit.redo());
    LO6RS_TEST_THROWS(edit.edit("x", 11));
    LO6RS_TEST_CHECK(a.m_x == 2);
    edit.transaction([&](CSession& e) {
        e.edit("x", 3);
        e.edit("x", 4);
        e.select(b);
        e.insertElement("values", 1, 8);
    });
    LO6RS_TEST_CHECK(a.m_x == 4 && b.m_values == std::vector<int>({2, 8, 3}));
    LO6RS_TEST_CHECK(!edit.undo() && !edit.redo());
    bool reached_failure_bool = false;
    LO6RS_TEST_THROWS(edit.transaction([&](CSession& e) {
        e.select(a);
        e.edit("x", 5);
        e.edit("x", 6);
        e.select(b);
        e.eraseElement("values", 1);
        e.addGenericText("Future", "42");
        e.editGenericText("Future", "99");
        reached_failure_bool = true;
        e.edit("x", 11);
    }));
    LO6RS_TEST_CHECK(reached_failure_bool);
    LO6RS_TEST_CHECK(a.m_x == 4 && b.m_values == std::vector<int>({2, 8, 3}));
    LO6RS_TEST_CHECK(!b.genericData() && !edit.undo() && !edit.redo());
    edit.transaction([&](CSession& e) {
        e.addGenericText("Future", "42");
        e.editGenericText("Future", "99");
    });
    LO6RS_TEST_CHECK(b.genericProperties().front().m_value.render() == "99");
    edit.eraseGeneric("Future");
    LO6RS_TEST_CHECK(b.genericProperties().empty());
    LO6RS_TEST_THROWS(edit.transaction([&](CSession& e) { e.undo(); }));
    LO6RS_TEST_THROWS(edit.transaction([&](CSession& e) { e.clearHistory(); }));
    LO6RS_TEST_CHECK(!edit.undo() && !edit.redo());
    CControlled controlled;
    edit.select(controlled);
    controlled.m_pReenter = &edit;
    LO6RS_TEST_THROWS(edit.edit("value", 7));
    LO6RS_TEST_CHECK(controlled.m_value == 1);
    controlled.m_pReenter = nullptr;
    edit.edit("value", 7);
    LO6RS_TEST_CHECK(controlled.m_value == 7 && !edit.undo());
}
// Rollback must restore the actual native snapshot even if an unchecked C++
// write had already violated the property's semantic constraints.
static void invalid_native_rollback() {
    for (auto retention : {HistoryRetention::RETAIN, HistoryRetention::DISCARD}) {
        CTestNode node;
        node.m_x = -1;
        CSession edit(retention);
        edit.select(node);
        LO6RS_TEST_THROWS(edit.transaction([](CSession& e) {
            e.edit("x", 3);
            e.edit("x", 4);
            e.editElement("values", 0, 11);
        }));
        LO6RS_TEST_CHECK(node.m_x == -1 && node.m_values == std::vector<int>({2, 3}));
        LO6RS_TEST_CHECK(!edit.undo() && !edit.redo());
    }
    CControlled blocked;
    CTestNode node;
    CSession edit;
    edit.transaction([&](CSession& e) {
        e.select(blocked);
        e.edit("value", 5);
        e.select(node);
        e.edit("x", 6);
    });
    // The first reverse step succeeds, but the managed setter then rejects.
    // The rollback of that first step must restore -1, not revalidate it.
    node.m_x = -1;
    blocked.m_bBlock = true;
    LO6RS_TEST_THROWS(edit.undo());
    LO6RS_TEST_CHECK(node.m_x == -1 && blocked.m_value == 5);
    blocked.m_bBlock = false;
    LO6RS_TEST_CHECK(edit.undo() && node.m_x == 1 && blocked.m_value == 1);
    LO6RS_TEST_CHECK(edit.redo() && node.m_x == 6 && blocked.m_value == 5);
}

int run() {
    try {
        native_change_results();
        replay_restoration_failure();
        grouped_restoration_failure();
        without_history();
        invalid_native_rollback();
        CTestNode a, b;
        CSession s;
        s.select(a);
        s.edit("x", 2);
        LO6RS_TEST_CHECK(s.undo() && a.m_x == 1);
        LO6RS_TEST_THROWS(s.transaction([&](CSession& e) {
            e.edit("x", 3);
            e.select(b);
            e.insertElement("values", 1, 5);
            e.edit("x", 11);
        }));
        LO6RS_TEST_CHECK(a.m_x == 1 && b.m_x == 1 && b.m_values == std::vector<int>({2, 3}));
        LO6RS_TEST_CHECK(s.redo() && a.m_x == 2);
        s.transaction([&](CSession& e) {
            e.select(a);
            e.edit("x", 4);
            e.edit("x", 5);
            e.select(b);
            e.insertElement("values", 0, 6);
        });
        LO6RS_TEST_CHECK(a.m_x == 5 && b.m_values == std::vector<int>({6, 2, 3}));
        LO6RS_TEST_CHECK(s.undo() && a.m_x == 2 && b.m_values == std::vector<int>({2, 3}));
        LO6RS_TEST_CHECK(s.redo() && a.m_x == 5 && b.m_values == std::vector<int>({6, 2, 3}));
        LO6RS_TEST_CHECK(s.undo());
        LO6RS_TEST_CHECK(s.undo() && a.m_x == 1);
        LO6RS_TEST_CHECK(!s.undo());
        LO6RS_TEST_CHECK(s.redo() && a.m_x == 2);
        s.transaction([](CSession&) {});
        LO6RS_TEST_CHECK(s.redo() && a.m_x == 5);
        LO6RS_TEST_THROWS(s.transaction([&](CSession& e) {
            e.select(a);
            e.edit("x", 9);
            e.transaction([](CSession&) {});
        }));
        LO6RS_TEST_CHECK(a.m_x == 5);
        LO6RS_TEST_THROWS(s.transaction([&](CSession& e) {
            e.select(a);
            e.edit("x", 8);
            e.undo();
        }));
        LO6RS_TEST_CHECK(a.m_x == 5);
        auto dying_ptr = std::make_unique<CTestNode>();
        s.transaction([&](CSession& e) {
            e.select(a);
            e.edit("x", 7);
            e.select(*dying_ptr);
            e.edit("x", 8);
        });
        dying_ptr.reset();
        LO6RS_TEST_THROWS(s.undo());
        LO6RS_TEST_CHECK(a.m_x == 7);
        // Generic values and native fields participate in the same history entry.
        CTestNode g;
        serialization::CContext c;
        c.policy().m_unknownFields = serialization::UnknownFieldPolicy::PRESERVE;
        std::istringstream in(R"({"X"=1;"Values"=[2;3;];"Future"=42;})");
        serialization::read_object(in, g, serialization::format<serialization::CText>(), c);
        CSession other;
        other.select(g);
        other.transaction([](CSession& e) {
            e.edit("x", 9);
            e.editGenericText("Future", "99");
        });
        LO6RS_TEST_CHECK(g.m_x == 9 && g.genericProperties()[0].m_value.render() == "99");
        LO6RS_TEST_CHECK(other.undo() && g.m_x == 1 &&
                         g.genericProperties()[0].m_value.render() == "42");
        LO6RS_TEST_CHECK(other.redo() && g.m_x == 9 &&
                         g.genericProperties()[0].m_value.render() == "99");
        // A failing history replay must restore actual pre-replay values, not
        // necessarily the recorded values (native code may have changed them).
        CControlled first, second;
        CSession replay;
        replay.transaction([&](CSession& e) {
            e.select(first);
            e.edit("value", 5);
            e.select(second);
            e.edit("value", 6);
        });
        first.m_bBlock = true;
        second.m_value = 9;
        LO6RS_TEST_THROWS(replay.undo());
        LO6RS_TEST_CHECK(first.m_value == 5 && second.m_value == 9);
        first.m_bBlock = false;
        LO6RS_TEST_CHECK(replay.undo() && first.m_value == 1 && second.m_value == 1);
        second.m_bBlock = true;
        LO6RS_TEST_THROWS(replay.redo());
        LO6RS_TEST_CHECK(first.m_value == 1 && second.m_value == 1);
        second.m_bBlock = false;
        LO6RS_TEST_CHECK(replay.redo() && first.m_value == 5 && second.m_value == 6);
        // A native setter must not invalidate history while the editor applies it.
        replay.select(first);
        first.m_pReenter = &replay;
        LO6RS_TEST_THROWS(replay.edit("value", 7));
        LO6RS_TEST_CHECK(first.m_value == 5);
        first.m_pReenter = nullptr;
        LO6RS_TEST_CHECK(replay.undo() && first.m_value == 1 && second.m_value == 1);
        std::cout << "editor transactions PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
} // namespace lo6rs_test_editor_transactions

#undef LO6RS_TEST_CHECK
#undef LO6RS_TEST_THROWS

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_editor_transactions::run();
}
#endif
