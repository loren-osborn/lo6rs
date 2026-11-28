#include "unknown_shared.hpp"
#include <iostream>
using namespace lo6rs::serialization;
int main() {
    auto factory = &split::Base::lo6rs_make_unknown;
    if (!factory)
        return 2;
    Context c;
    c.unknown_classes = UnknownClassPolicy::preserve;
    std::istringstream s(
        R"({"Classes"=[2;"Split Holder";"Future Split";];"Objects"=[2;{"Target"="2";};{"Data"=42;};];})");
    auto graph = read_graph(s, format<LegacyText>(), c);
    auto& root = dynamic_cast<split::Holder&>(graph.root());
    if (!root.target || root.target->action() != -1 ||
        root.target->generic_properties().size() != 1)
        return 1;
    auto definition = std::make_unique<lo6rs::CRuntimeDefinedClass>(
        lo6rs::Name{"RuntimeSplit", "Runtime Split"}, &split::Base::static_class_info());
    definition->implement_method("action", [](lo6rs::ObjectView, const std::vector<std::any>&) -> std::any {
        return 19;
    });
    auto runtime = lo6rs::register_runtime_class(std::move(definition)).create();
    if (dynamic_cast<split::Base&>(*runtime).action() != 19)
        return 3;
    std::cout << "split-TU unknown factory PASS\n";
}
