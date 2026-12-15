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
    enum class Replay { UNDO, REDO, ROLLBACK };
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
    // have changed an object since the history entry was recorded). Explicit
    // undo/redo remain checked edits; failure recovery restores exact snapshots.
    static void applyBatch(const Batch& batch, Replay direction) {
        const bool forward_bool = direction == Replay::REDO;
        const bool restore_bool = direction == Replay::ROLLBACK;
        struct CApplied {
            std::size_t m_index;
            memory::any m_previous;
        };
        memory::Vector<CApplied> applied;
        applied.reserve(batch.size());
        for (auto& c : batch)
            (void)c.m_object.get();
        CCallStackDebugContext ctx;
        const auto snapshot = [&](const CChange& change) {
            auto result = change.snapshotImpl(ctx);
            if (result.m_result.encounteredError())
                raise_edit_failure(result.failure());
            return ::lo6rs::detail::take_fresh_success(std::move(result.m_result));
        };
        try {
            for (std::size_t k = 0; k < batch.size(); ++k) {
                auto i = forward_bool ? k : batch.size() - 1 - k;
                auto& c = batch[i];
                auto previous = snapshot(c);
                c.apply(forward_bool ? c.m_after : c.m_before, previous, restore_bool);
                applied.push_back({i, std::move(previous)});
            }
        } catch (...) {
            try {
                for (auto i = applied.rbegin(); i != applied.rend(); ++i) {
                    auto& c = batch[i->m_index];
                    auto current = snapshot(c);
                    c.apply(i->m_previous, current, true);
                }
            } catch (...) {
                throw std::runtime_error("editor batch rollback failed");
            }
            throw;
        }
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
        m_bGrouping = true;
        try {
            std::invoke(std::forward<Edit>(edit));
        } catch (...) {
            m_bGrouping = false;
            try {
                CMutationScope scope(m_bApplying);
                applyBatch(m_pending, Replay::ROLLBACK);
            } catch (...) {
                m_pending.clear();
                throw std::runtime_error("editor transaction rollback failed");
            }
            m_pending.clear();
            throw;
        }
        m_bGrouping = false;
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
        applyBatch(m_undo.back(), Replay::UNDO);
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
        applyBatch(m_redo.back(), Replay::REDO);
        m_undo.push_back(std::move(m_redo.back()));
        m_redo.pop_back();
        return true;
    }
};
} // namespace lo6rs::editor::internal
