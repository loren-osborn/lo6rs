#pragma once
#include <lorrs/scripting.hpp>
namespace lorrs::scripting {
// Optional adapter for trusted application scripts. The core has no engine dependency.
class DuktapeEngine {
    struct Impl; memory::UniquePtr<Impl> impl_;
public:
    DuktapeEngine(); ~DuktapeEngine();
    DuktapeEngine(const DuktapeEngine&)=delete; DuktapeEngine& operator=(const DuktapeEngine&)=delete;
    void bind(std::string_view global,CObject& object);
    void bind_list_item(std::string_view global,const CListBase& list,std::int32_t index);
    // Primitive result or undefined/null. Object wrappers are used inside scripts.
    Value evaluate(std::string_view source);
};
}
