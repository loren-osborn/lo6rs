#include "unknown_shared.hpp"
#include <lo6rs/graph.hpp>
#include <lo6rs/tree.hpp>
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
    auto graph = read_graph_permissive<split::Base>(s, format<CLegacyText>(), c);
    auto& root = dynamic_cast<split::Holder&>(graph.root());
    if (!root.target || root.target->action() != -1 ||
        root.target->generic_properties().size() != 1)
        return 1;
    auto definition = std::make_unique<lo6rs::CRuntimeDefinedClass>(
        lo6rs::Name{"RuntimeSplit", "Runtime Split"}, &split::Base::static_class_info());
    definition->implement_method(
        "action",
        [](lo6rs::CObjectView, const std::vector<lo6rs::memory::any>&) -> lo6rs::memory::any {
            return 19;
        });
    auto runtime = lo6rs::register_runtime_class(std::move(definition)).create();
    if (dynamic_cast<split::Base&>(*runtime).action() != 19)
        return 3;
    // Inherited signatures are neither re-registered nor silently omitted.
    for (auto* native :
         {&split::Derived::static_class_info(), &split::InheritedOnly::static_class_info()}) {
        if (&native->method("action") != &split::Base::static_class_info().method("action"))
            return 4;
        const auto expected_baseline = native == &split::Derived::static_class_info() ? 8 : 3;
        auto unknown = lo6rs::detail::make_unknown(*native);
        if (dynamic_cast<split::Base&>(*unknown).action() != -1 ||
            dynamic_cast<const split::Base&>(*unknown).baseline() != expected_baseline ||
            &unknown->class_info() != native)
            return 5;
        auto child = std::make_unique<lo6rs::CRuntimeDefinedClass>(
            lo6rs::Name{std::string(native->name().programmatic) + "Runtime",
                        std::string(native->name().human) + " Runtime"},
            native);
        child->implement_method(
            "action",
            [](lo6rs::CObjectView, const std::vector<lo6rs::memory::any>&) -> lo6rs::memory::any {
                return 27;
            });
        if (native == &split::Derived::static_class_info())
            child->implement_method("bonus",
                                    [](lo6rs::CObjectView, const std::vector<lo6rs::memory::any>&)
                                        -> lo6rs::memory::any { return 11; });
        auto object = lo6rs::register_runtime_class(std::move(child)).create();
        if (dynamic_cast<split::Base&>(*object).action() != 27 ||
            dynamic_cast<const split::Base&>(*object).baseline() != expected_baseline)
            return 6;
        if (auto* derived = dynamic_cast<split::Derived*>(object.get());
            derived && derived->bonus() != 11)
            return 7;
    }
    // A native descriptor must not replace an inherited runtime extension
    // with an ordinary reflected method of the same key.
    lo6rs::CClassInfo shadow(lo6rs::Name{"Shadow", "Shadow"}, &split::Base::static_class_info());
    shadow.add_method(lo6rs::Name{"baseline", "Shadow baseline"}, &split::Derived::baseline,
                      lo6rs::integer_type<int>());
    bool rejected = false;
    try {
        lo6rs::detail::install_default_bridges<split::Derived>(shadow);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    if (!rejected || shadow.generated_unknown_factory() || shadow.generated_runtime_factory())
        return 8;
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
    try {
        (void)read_tree_strict(strict, format<Text>());
        return 5;
    } catch (const Error&) {
    }
    std::istringstream existing("!");
    try {
        read_object_strict(existing, target, format<Text>());
        return 6;
    } catch (const Error&) {
        if (existing.peek() != '!')
            return 7;
    }
    std::cout << "split-TU unknown factory PASS\n";
}
