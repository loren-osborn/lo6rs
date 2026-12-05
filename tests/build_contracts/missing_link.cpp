#include "registered.hpp"
LO6RS_BEGIN_CLASS_NAMED(sample::CParent, "sample::Parent", "Parent")
LO6RS_PROPERTY(value, "Value", lo6rs::value_type<CCustom>());
LO6RS_END_CLASS()
int main() {
    return lo6rs::class_registry().empty();
}
