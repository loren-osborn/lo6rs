#include "unknown_shared.hpp"
#include <lo6rs/tree.hpp>
#include <iostream>
using namespace lo6rs::serialization;
int main() {
    Context c;
    std::istringstream s(
        R"({"Classes"=[2;"Split Holder";"Future Split";];"Objects"=[2;{"Target"="2";};{"Data"=42;};];})");
    auto graph = read_graph_permissive<split::Base>(s, format<LegacyText>(), c);
    auto& root = dynamic_cast<split::Holder&>(graph.root());
    if (!root.target || root.target->action() != -1 ||
        root.target->generic_properties().size() != 1)
        return 1;
    const std::string tree = R"("Split Holder" { "Target" = "Future Split" { "Data" = 42; }; })";
    std::istringstream t(tree);
    auto restored = read_tree_permissive<split::Base>(t, format<Text>());
    auto& target = *dynamic_cast<split::Holder&>(*restored).target;
    if (target.action() != -1 || target.generic_properties().size() != 1)
        return 2;
    std::istringstream forest(tree);
    if (read_tree_section_permissive<split::Base>(forest, tree.size(), format<Text>()).size() != 1)
        return 3;
    std::istringstream fields(R"({"Extra"=7;})");
    auto known = split::Base::lo6rs_make_unknown();
    read_object_permissive<split::Base>(fields, *known, format<Text>());
    if (known->generic_properties().size() != 1)
        return 4;
    std::istringstream strict(tree);
    try { (void)read_tree_strict(strict, format<Text>()); return 5; }
    catch (const Error&) {}
    std::istringstream existing("!");
    try { read_object_strict(existing, target, format<Text>()); return 6; }
    catch (const Error&) { if (existing.peek() != '!') return 7; }
    std::cout << "split-TU unknown factory PASS\n";
}
