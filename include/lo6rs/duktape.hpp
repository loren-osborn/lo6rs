#pragma once
#include <lo6rs/scripting.hpp>
namespace lo6rs::scripting {
// Optional adapter for trusted application scripts. The core has no engine dependency.
class DuktapeEngine {
    struct Impl;
    memory::UniquePtr<Impl> impl_;

public:
    DuktapeEngine();
    // The borrowed engine-neutral session must outlive this engine.
    explicit DuktapeEngine(Session& session);
    ~DuktapeEngine();
    DuktapeEngine(const DuktapeEngine&) = delete;
    DuktapeEngine& operator=(const DuktapeEngine&) = delete;
    void bind(std::string_view global, CObject& object);
    void bind(std::string_view global, const CObject& object);
    void bind_list_item(std::string_view global, const CListBase& list, std::int32_t index);
    // Primitive result or undefined/null. Object wrappers are used inside scripts.
    Value evaluate(std::string_view source);
    // Late-bound named global, invoked synchronously with reflected values.
    Value call_global(std::string_view name, const Array& args);
};
} // namespace lo6rs::scripting
