/** @file
 * @brief Section dependency planning and borrowed per-document services.
 */
#pragma once
#include <lo6rs/formats/context.hpp>
#include <lo6rs/stream/boundaries.hpp>
#include <algorithm>

namespace lo6rs::serialization {
class StreamIndexCodec;
/// Section identity and dependencies required before reading or finalization.
struct StreamSectionSpec {
    std::string name;
    memory::Vector<std::string> read_dependencies;
};
// Physical order is the declaration order. Read dependencies are a DAG;
// reverse order finalizes discovery producers before their dependencies.
/// Validated section order. Declaration order determines physical placement;
/// dependency order determines reading, and reverse order determines finalization.
class StreamSectionPlan {
    memory::Vector<StreamSectionSpec> sections_;
    memory::Vector<std::size_t> read_, finalize_;

public:
    explicit StreamSectionPlan(memory::Vector<StreamSectionSpec> sections)
        : sections_(std::move(sections)) {
        memory::UnorderedMap<std::string, std::size_t> names;
        for (std::size_t i = 0; i < sections_.size(); ++i)
            if (sections_[i].name.empty() || !names.emplace(sections_[i].name, i).second)
                throw Error("empty or duplicate stream section name");
        memory::Vector<memory::Vector<std::size_t>> dependencies(sections_.size());
        for (std::size_t i = 0; i < sections_.size(); ++i) {
            memory::UnorderedSet<std::size_t> seen;
            for (const auto& name : sections_[i].read_dependencies) {
                auto found = names.find(name);
                if (found == names.end() || !seen.insert(found->second).second)
                    throw Error("missing or duplicate stream section dependency");
                dependencies[i].push_back(found->second);
            }
        }
        // Stable topological ordering, without recursive stack growth.
        memory::Vector<bool> complete(sections_.size());
        while (read_.size() < sections_.size()) {
            bool progress = false;
            for (std::size_t i = 0; i < sections_.size(); ++i) {
                if (complete[i] || !std::all_of(dependencies[i].begin(), dependencies[i].end(),
                                                [&](std::size_t d) { return complete[d]; }))
                    continue;
                complete[i] = true;
                read_.push_back(i);
                progress = true;
            }
            if (!progress)
                throw Error("cyclic stream section dependencies");
        }
        finalize_.assign(read_.rbegin(), read_.rend());
    }
    const auto& sections() const noexcept {
        return sections_;
    }
    const auto& read_order() const noexcept {
        return read_;
    }
    const auto& finalization_order() const noexcept {
        return finalize_;
    }
};
class StreamStringPool {
public:
    virtual ~StreamStringPool() = default;
    virtual std::size_t intern_string(std::string_view, const Context&) = 0;
    virtual std::string_view lookup_string(std::size_t) const = 0;
};
enum class StreamDirection { read, write };
struct StreamStringServices;
/// Mutable state owned by one document session, never shared across documents.
class StreamSectionState {
public:
    virtual ~StreamSectionState() = default;
    virtual void write(std::ostream&, const Context&, const StreamStringServices&) = 0;
    virtual void read(std::istream&, const Context&, const StreamStringServices&) = 0;
};
/// Immutable section configuration and factory for document-local state.
class StreamSectionComponent {
public:
    virtual ~StreamSectionComponent() = default;
    virtual StreamSectionSpec specification() const = 0;
    virtual StreamRepresentation representation() const noexcept = 0;
    virtual std::unique_ptr<StreamSectionState> create(StreamDirection, const Context&) const = 0;
};
class StreamSectionStates {
    memory::Map<std::string, std::unique_ptr<StreamSectionState>, std::less<>> states_;

public:
    void add(std::string name, std::unique_ptr<StreamSectionState> state) {
        if (!state || !states_.emplace(std::move(name), std::move(state)).second)
            throw Error("invalid stream section state");
    }
    StreamSectionState& at(std::string_view name) const {
        auto i = states_.find(name);
        if (i == states_.end())
            throw Error("missing stream section state");
        return *i->second;
    }
};
/// Borrowed services; their owners must outlive the string operations using them.
struct StreamStringServices {
    StreamStringPool* pool = nullptr;
    const StreamIndexCodec* indices = nullptr;
    const StreamSectionStates* sections = nullptr;
    StreamSectionState& section(std::string_view name) const {
        if (!sections)
            throw Error("missing stream section services");
        return sections->at(name);
    }
};
} // namespace lo6rs::serialization
