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
    bool m_grouping = false, m_applying = false;
    enum class Replay { undo, redo };
    struct CMutationScope {
        bool& flag;
        explicit CMutationScope(bool& active) : flag(active) {
            if (flag)
                throw std::logic_error("reentrant editor mutation");
            flag = true;
        }
        ~CMutationScope() {
            flag = false;
        }
    };
    // Undo a batch in reverse edit order; redo in forward order. Preserve
    // actual pre-operation values if a later change fails (native code may
    // have changed an object since the history entry was recorded).
    static void apply_batch(const Batch& batch, Replay direction) {
        const bool forward = direction == Replay::redo;
        struct CApplied {
            std::size_t index;
            memory::any previous;
        };
        memory::Vector<CApplied> applied;
        applied.reserve(batch.size());
        for (auto& c : batch)
            (void)c.object.get();
        try {
            for (std::size_t k = 0; k < batch.size(); ++k) {
                auto i = forward ? k : batch.size() - 1 - k;
                auto& c = batch[i];
                auto previous = c.snapshot();
                c.apply(forward ? c.after : c.before, previous);
                applied.push_back({i, std::move(previous)});
            }
        } catch (...) {
            try {
                for (auto i = applied.rbegin(); i != applied.rend(); ++i) {
                    auto& c = batch[i->index];
                    auto current = c.snapshot();
                    c.apply(i->previous, current);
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
        CMutationScope scope(m_applying);
        if (m_grouping) {
            m_pending.reserve(m_pending.size() + 1);
            change.apply(change.after, change.before);
            m_pending.push_back(std::move(change));
        } else if (m_retention == HistoryRetention::RETAIN) {
            Batch batch;
            batch.reserve(1);
            m_undo.reserve(m_undo.size() + 1);
            change.apply(change.after, change.before);
            batch.push_back(std::move(change));
            m_undo.push_back(std::move(batch));
            m_redo.clear();
        } else
            change.apply(change.after, change.before);
    }
    void require_no_group() const {
        if (m_applying)
            throw std::logic_error("reentrant editor mutation");
        if (m_grouping)
            throw std::logic_error("operation not supported inside editor transaction");
    }
    // Only reflected edits are transactional. User callbacks must not make
    // untracked native changes; selecting other live objects is permitted.
    template <class Edit> void transaction(Edit&& edit) {
        require_no_group();
        if (m_retention == HistoryRetention::RETAIN)
            m_undo.reserve(m_undo.size() + 1);
        m_grouping = true;
        try {
            std::invoke(std::forward<Edit>(edit));
        } catch (...) {
            m_grouping = false;
            try {
                CMutationScope scope(m_applying);
                apply_batch(m_pending, Replay::undo);
            } catch (...) {
                m_pending.clear();
                throw std::runtime_error("editor transaction rollback failed");
            }
            m_pending.clear();
            throw;
        }
        m_grouping = false;
        if (!m_pending.empty() && m_retention == HistoryRetention::RETAIN) {
            m_undo.push_back(std::move(m_pending));
            m_redo.clear();
        }
        m_pending.clear();
    }
    // History snapshots are owning values (including retaining resource indices).
    void clear_history() {
        require_no_group();
        m_undo.clear();
        m_redo.clear();
    }
    bool undo() {
        require_no_group();
        CMutationScope scope(m_applying);
        if (m_undo.empty())
            return false;
        m_redo.reserve(m_redo.size() + 1);
        apply_batch(m_undo.back(), Replay::undo);
        m_redo.push_back(std::move(m_undo.back()));
        m_undo.pop_back();
        return true;
    }
    bool redo() {
        require_no_group();
        CMutationScope scope(m_applying);
        if (m_redo.empty())
            return false;
        m_undo.reserve(m_undo.size() + 1);
        apply_batch(m_redo.back(), Replay::redo);
        m_undo.push_back(std::move(m_redo.back()));
        m_redo.pop_back();
        return true;
    }
};
} // namespace lo6rs::editor::internal
