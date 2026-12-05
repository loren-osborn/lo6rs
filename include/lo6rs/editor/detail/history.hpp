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
class History {
    static_assert(std::is_nothrow_move_constructible_v<Change>);
    using Batch = memory::Vector<Change>;
    memory::Vector<Batch> undo_, redo_;
    Batch pending_;
    HistoryRetention retention_ = HistoryRetention::RETAIN;
    bool grouping_ = false, applying_ = false;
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
        struct Applied {
            std::size_t index;
            memory::any previous;
        };
        memory::Vector<Applied> applied;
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
    explicit History(HistoryRetention retention = HistoryRetention::RETAIN)
        : retention_(retention) {}

    /// Reserve storage for rollback or retained history before mutating.
    void record(Change change) {
        CMutationScope scope(applying_);
        if (grouping_) {
            pending_.reserve(pending_.size() + 1);
            change.apply(change.after, change.before);
            pending_.push_back(std::move(change));
        } else if (retention_ == HistoryRetention::RETAIN) {
            Batch batch;
            batch.reserve(1);
            undo_.reserve(undo_.size() + 1);
            change.apply(change.after, change.before);
            batch.push_back(std::move(change));
            undo_.push_back(std::move(batch));
            redo_.clear();
        } else
            change.apply(change.after, change.before);
    }
    void require_no_group() const {
        if (applying_)
            throw std::logic_error("reentrant editor mutation");
        if (grouping_)
            throw std::logic_error("operation not supported inside editor transaction");
    }
    // Only reflected edits are transactional. User callbacks must not make
    // untracked native changes; selecting other live objects is permitted.
    template <class Edit> void transaction(Edit&& edit) {
        require_no_group();
        if (retention_ == HistoryRetention::RETAIN)
            undo_.reserve(undo_.size() + 1);
        grouping_ = true;
        try {
            std::invoke(std::forward<Edit>(edit));
        } catch (...) {
            grouping_ = false;
            try {
                CMutationScope scope(applying_);
                apply_batch(pending_, Replay::undo);
            } catch (...) {
                pending_.clear();
                throw std::runtime_error("editor transaction rollback failed");
            }
            pending_.clear();
            throw;
        }
        grouping_ = false;
        if (!pending_.empty() && retention_ == HistoryRetention::RETAIN) {
            undo_.push_back(std::move(pending_));
            redo_.clear();
        }
        pending_.clear();
    }
    // History snapshots are owning values (including retaining resource indices).
    void clear_history() {
        require_no_group();
        undo_.clear();
        redo_.clear();
    }
    bool undo() {
        require_no_group();
        CMutationScope scope(applying_);
        if (undo_.empty())
            return false;
        redo_.reserve(redo_.size() + 1);
        apply_batch(undo_.back(), Replay::undo);
        redo_.push_back(std::move(undo_.back()));
        undo_.pop_back();
        return true;
    }
    bool redo() {
        require_no_group();
        CMutationScope scope(applying_);
        if (redo_.empty())
            return false;
        undo_.reserve(undo_.size() + 1);
        apply_batch(redo_.back(), Replay::redo);
        undo_.push_back(std::move(redo_.back()));
        redo_.pop_back();
        return true;
    }
};
} // namespace lo6rs::editor::internal
