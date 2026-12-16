/** @file
 * @brief Transactional reflected edit history, independent of UI and selection.
 */
#pragma once
#include <lo6rs/editor/detail/change.hpp>

namespace lo6rs::editor {
/// Whether successful reflected edits keep snapshots for later undo/redo.
/// Both policies retain temporary snapshots needed for transactional rollback.
enum class HistoryRetention { RETAIN, DISCARD };
} // namespace lo6rs::editor

namespace lo6rs::editor::internal {
/// Records and replays reflected changes independently of selection and UI.
class CHistory {
    static_assert(std::is_nothrow_move_constructible_v<CChange>);
    using Batch = memory::Vector<CChange>;
    memory::Vector<Batch> m_undo, m_redo;
    Batch m_pending;
    HistoryRetention m_retention = HistoryRetention::RETAIN;
    bool m_bGrouping = false, m_bApplying = false;
    enum class Replay { UNDO, REDO };
    struct CMutationScope {
        bool& m_bFlag;
        explicit CMutationScope(bool& active_bool) : m_bFlag(active_bool) {
            if (m_bFlag)
                throw std::logic_error("reentrant editor mutation");
            m_bFlag = true;
        }
        ~CMutationScope() {
            m_bFlag = false;
        }
    };
    // Undo a batch in reverse edit order; redo in forward order. Preserve
    // actual pre-operation values if a later change fails (native code may
    // have changed an object since the history entry was recorded).
    static std::optional<CEditFailure> applyBatch(const Batch& batch, Replay direction,
                                                  CCallStackDebugContext& ctx) {
        LO6RS_DISABLE_EXCEPTIONS_IN_SCOPE(ctx);
        const bool forward_bool = direction == Replay::REDO;
        CCallStackDebugContext::CFrame frame(ctx, {forward_bool ? "editor redo" : "editor undo"});
        struct CApplied {
            std::size_t m_index;
            memory::any m_previous;
        };
        memory::Vector<CApplied> applied;
        applied.reserve(batch.size());
        // A dead target prevents ordinary replay before any mutation occurs.
        for (const auto& c : batch) {
            const auto object = c.m_object.getImpl(ctx);
            if (object.encounteredError())
                return CEditAttempt<CObject*>(object).failure();
        }
        std::optional<CEditFailure> failure;
        for (std::size_t k = 0; k < batch.size(); ++k) {
            auto i = forward_bool ? k : batch.size() - 1 - k;
            const auto& c = batch[i];
            auto snapshot = c.snapshotImpl(ctx);
            if (snapshot.m_result.encounteredError()) {
                failure.emplace(snapshot.failure());
                break;
            }
            auto previous = ::lo6rs::detail::take_fresh_success(std::move(snapshot.m_result));
            if (auto rejected =
                    c.applyImpl(forward_bool ? c.m_after : c.m_before, previous, false, ctx)) {
                failure.emplace(std::move(*rejected));
                break;
            }
            applied.push_back({i, std::move(previous)});
        }
        if (!failure)
            return std::nullopt;
        // Restoration is not another checked edit. Do not take fresh snapshots
        // or undo successful restorations when another restoration fails.
        for (auto i = applied.rbegin(); i != applied.rend(); ++i) {
            const auto restored = batch[i->m_index].applyValueImpl(i->m_previous, true, ctx);
            if (restored.m_result.encounteredError()) {
                auto combined = edit_rollback_failure(std::move(*failure), restored.failure(), ctx,
                                                      "editor batch rollback failed");
                failure.emplace(std::move(combined));
            }
        }
        return failure;
    }
    // A failed group must restore every recorded edit in reverse order even
    // if an individual target expired or a managed restoration fails.
    static std::optional<CEditFailure> rollbackBatch(const Batch& batch,
                                                     CCallStackDebugContext& ctx) {
        CCallStackDebugContext::CFrame frame(ctx, {"editor transaction rollback"});
        std::optional<CEditFailure> failure;
        for (auto i = batch.rbegin(); i != batch.rend(); ++i) {
            const auto restored = i->applyValueImpl(i->m_before, true, ctx);
            if (restored.m_result.hasValue())
                continue;
            if (!failure)
                failure.emplace(restored.failure());
            else {
                auto combined = edit_rollback_failure(std::move(*failure), restored.failure(), ctx,
                                                      "additional editor restoration failed");
                failure.emplace(std::move(combined));
            }
        }
        return failure;
    }

public:
    explicit CHistory(HistoryRetention retention = HistoryRetention::RETAIN)
        : m_retention(retention) {}

    /// Reserve storage for rollback or retained history before mutating.
    void record(CChange change) {
        CMutationScope scope(m_bApplying);
        if (m_bGrouping) {
            m_pending.reserve(m_pending.size() + 1);
            change.apply(change.m_after, change.m_before);
            m_pending.push_back(std::move(change));
        } else if (m_retention == HistoryRetention::RETAIN) {
            Batch batch;
            batch.reserve(1);
            m_undo.reserve(m_undo.size() + 1);
            change.apply(change.m_after, change.m_before);
            batch.push_back(std::move(change));
            m_undo.push_back(std::move(batch));
            m_redo.clear();
        } else
            change.apply(change.m_after, change.m_before);
    }
    void requireNoGroup() const {
        if (m_bApplying)
            throw std::logic_error("reentrant editor mutation");
        if (m_bGrouping)
            throw std::logic_error("operation not supported inside editor transaction");
    }
    // Only reflected edits are transactional. User callbacks must not make
    // untracked native changes; selecting other live objects is permitted.
    template <class Edit> void transaction(Edit&& edit) {
        requireNoGroup();
        if (m_retention == HistoryRetention::RETAIN)
            m_undo.reserve(m_undo.size() + 1);
        CCallStackDebugContext ctx;
        CCallStackDebugContext::CFrame frame(ctx, {"editor transaction"});
        const auto edited = [&] {
            CMutationScope grouping(m_bGrouping);
            return legacy_edit_attempt<std::monostate>(ctx, [&] {
                std::invoke(std::forward<Edit>(edit));
                return std::monostate{};
            });
        }();
        if (edited.m_result.encounteredError()) {
            CMutationScope scope(m_bApplying);
            auto restored = rollbackBatch(m_pending, ctx);
            m_pending.clear();
            if (restored)
                raise_edit_failure(edit_rollback_failure(edited.failure(), std::move(*restored),
                                                         ctx,
                                                         "editor transaction rollback failed"));
            raise_edit_failure(edited.failure());
        }
        if (!m_pending.empty() && m_retention == HistoryRetention::RETAIN) {
            m_undo.push_back(std::move(m_pending));
            m_redo.clear();
        }
        m_pending.clear();
    }
    // History snapshots are owning values (including retaining resource indices).
    void clearHistory() {
        requireNoGroup();
        m_undo.clear();
        m_redo.clear();
    }
    bool undo() {
        requireNoGroup();
        CMutationScope scope(m_bApplying);
        if (m_undo.empty())
            return false;
        m_redo.reserve(m_redo.size() + 1);
        CCallStackDebugContext ctx;
        if (auto failure = applyBatch(m_undo.back(), Replay::UNDO, ctx))
            raise_edit_failure(std::move(*failure));
        m_redo.push_back(std::move(m_undo.back()));
        m_undo.pop_back();
        return true;
    }
    bool redo() {
        requireNoGroup();
        CMutationScope scope(m_bApplying);
        if (m_redo.empty())
            return false;
        m_undo.reserve(m_undo.size() + 1);
        CCallStackDebugContext ctx;
        if (auto failure = applyBatch(m_redo.back(), Replay::REDO, ctx))
            raise_edit_failure(std::move(*failure));
        m_undo.push_back(std::move(m_redo.back()));
        m_redo.pop_back();
        return true;
    }
};
} // namespace lo6rs::editor::internal
