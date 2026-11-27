#pragma once
#include <lo6rs/script_class_declarations.hpp>

namespace alife {
lo6rs::scripting::ClassDeclarations::CallableResolver javascript_behavior_resolver(
    const std::shared_ptr<lo6rs::scripting::Session>& session);
}
