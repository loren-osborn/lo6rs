/** @file
 * @brief Transactional reflected edit history, independent of UI and selection.
 */
#pragma once
#include <lo6rs/serialization/generic_edits.hpp>
#include <lo6rs/reflection/object_view.hpp>
#include <variant>

namespace lo6rs::editor::internal {
struct GenericStructure {};
struct DynamicStructure {};
/// A change owns snapshots but only borrows the target object. The target kind
/// determines the snapshot type; structural changes use whole-bag snapshots.
struct Change {
    ObjectView object;
    std::variant<const CProperty*, std::string, GenericStructure, DynamicStructure> target;
    std::any before, after;
};

/// Records and replays reflected changes independently of selection and UI.
class History {
    static_assert(std::is_nothrow_move_constructible_v<Change>);
    using Batch = memory::Vector<Change>;
    memory::Vector<Batch> undo_, redo_;
    Batch pending_;
    bool grouping_ = false, applying_ = false;
    enum class Replay { undo, redo };
    struct MutationScope {
        bool& flag;
        explicit MutationScope(bool& active) : flag(active) {
            if (flag)
                throw std::logic_error("reentrant editor mutation");
            flag = true;
        }
        ~MutationScope() {
            flag = false;
        }
    };
    static void assign_transaction(const CProperty& p, CObject& o, const std::any& next,
                                   const std::any& before) {
        try {
            p.assign(o, next);
        } catch (...) {
            try {
                p.restore(o, before);
            } catch (...) {
                throw std::runtime_error("editor rollback failed: native assignment threw");
            }
            throw;
        }
    }
    static std::any snapshot(const Change& c) {
        auto& o = c.object.get();
        if (auto p = std::get_if<const CProperty*>(&c.target))
            return (*p)->type().copy_value((*p)->address(o));
        if (std::holds_alternative<GenericStructure>(c.target))
            return serialization::generic_snapshot(o);
        if (std::holds_alternative<DynamicStructure>(c.target))
            return o.dynamic_snapshot();
        for (auto& field : o.generic_properties())
            if (field.key == std::string_view(std::get<std::string>(c.target)))
                return field;
        throw std::out_of_range("unknown generic property");
    }
    static void apply(const Change& c, const std::any& value, const std::any& current) {
        auto& o = c.object.get();
        if (auto p = std::get_if<const CProperty*>(&c.target))
            assign_transaction(**p, o, value, current);
        else if (std::holds_alternative<GenericStructure>(c.target))
            serialization::replace_generic_snapshot(
                o, std::any_cast<const serialization::GenericSnapshot&>(value));
        else if (std::holds_alternative<DynamicStructure>(c.target))
            o.set_dynamic_properties(std::any_cast<const DynamicPropertyBag&>(value));
        else
            o.replace_generic_property(std::any_cast<const serialization::GenericProperty&>(value));
    }
    // Undo a batch in reverse edit order; redo in forward order. Preserve
    // actual pre-operation values if a later change fails (native code may
    // have changed an object since the history entry was recorded).
    static void apply_batch(const Batch& batch, Replay direction) {
        const bool forward = direction == Replay::redo;
        struct Applied {
            std::size_t index;
            std::any previous;
        };
        memory::Vector<Applied> applied;
        applied.reserve(batch.size());
        for (auto& c : batch)
            (void)c.object.get();
        try {
            for (std::size_t k = 0; k < batch.size(); ++k) {
                auto i = forward ? k : batch.size() - 1 - k;
                auto& c = batch[i];
                auto previous = snapshot(c);
                apply(c, forward ? c.after : c.before, previous);
                applied.push_back({i, std::move(previous)});
            }
        } catch (...) {
            try {
                for (auto i = applied.rbegin(); i != applied.rend(); ++i) {
                    auto& c = batch[i->index];
                    auto current = snapshot(c);
                    apply(c, i->previous, current);
                }
            } catch (...) {
                throw std::runtime_error("editor batch rollback failed");
            }
            throw;
        }
    }
public:
    /// Reserve all history storage before changing the object.
    void record(Change change) {
        MutationScope scope(applying_);
        if (grouping_) {
            pending_.reserve(pending_.size() + 1);
            apply(change, change.after, change.before);
            pending_.push_back(std::move(change));
        } else {
            Batch batch;
            batch.reserve(1);
            undo_.reserve(undo_.size() + 1);
            apply(change, change.after, change.before);
            batch.push_back(std::move(change));
            undo_.push_back(std::move(batch));
            redo_.clear();
        }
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
        undo_.reserve(undo_.size() + 1);
        grouping_ = true;
        try {
            std::invoke(std::forward<Edit>(edit));
        } catch (...) {
            grouping_ = false;
            try {
                MutationScope scope(applying_);
                apply_batch(pending_, Replay::undo);
            } catch (...) {
                pending_.clear();
                throw std::runtime_error("editor transaction rollback failed");
            }
            pending_.clear();
            throw;
        }
        grouping_ = false;
        if (!pending_.empty()) {
            undo_.push_back(std::move(pending_));
            pending_.clear();
            redo_.clear();
        }
    }
    // History snapshots are owning values (including retaining resource indices).
    void clear_history() {
        require_no_group();
        undo_.clear();
        redo_.clear();
    }
    bool undo() {
        require_no_group();
        MutationScope scope(applying_);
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
        MutationScope scope(applying_);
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
