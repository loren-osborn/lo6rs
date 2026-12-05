#pragma once
#include <lo6rs/script_class_declarations.hpp>

namespace alife {
lo6rs::scripting::CClassDeclarations::CallableResolver
javascript_behavior_resolver(const std::shared_ptr<lo6rs::scripting::CSession>& session);
}
