#include "unknown_shared.hpp"
#include <lo6rs/graph.hpp>
#include <lo6rs/tree.hpp>
#include <iostream>
using namespace lo6rs::serialization;
int main() {
    auto factory = &split::CBase::lo6rsMakeUnknown;
    if (!factory)
        return 2;
    CContext c;
    c.m_unknownClasses = UnknownClassPolicy::PRESERVE;
    std::istringstream s(
        R"({"Classes"=[2;"Split Holder";"Future Split";];"Objects"=[2;{"Target"="2";};{"Data"=42;};];})");
    auto graph = read_graph_permissive<split::CBase>(s, format<CLegacyText>(), c);
    auto& root = dynamic_cast<split::CHolder&>(graph.root());
    if (!root.target || root.target->action() != -1 ||
        root.target->genericProperties().size() != 1)
        return 1;
    auto definition = std::make_unique<lo6rs::CRuntimeDefinedClass>(
        lo6rs::CName{"RuntimeSplit", "Runtime Split"}, &split::CBase::staticClassInfo());
    definition->implementMethod(
        "action",
        [](lo6rs::CObjectView, const std::vector<lo6rs::memory::any>&) -> lo6rs::memory::any {
            return 19;
        });
    auto runtime = lo6rs::register_runtime_class(std::move(definition)).create();
    if (dynamic_cast<split::CBase&>(*runtime).action() != 19)
        return 3;
    // Inherited signatures are neither re-registered nor silently omitted.
    for (auto* native :
         {&split::CDerived::staticClassInfo(), &split::CInheritedOnly::staticClassInfo()}) {
        if (&native->method("action") != &split::CBase::staticClassInfo().method("action"))
            return 4;
        const auto expected_baseline = native == &split::CDerived::staticClassInfo() ? 8 : 3;
        auto unknown = lo6rs::detail::make_unknown(*native);
        if (dynamic_cast<split::CBase&>(*unknown).action() != -1 ||
            dynamic_cast<const split::CBase&>(*unknown).baseline() != expected_baseline ||
            &unknown->classInfo() != native)
            return 5;
        auto child = std::make_unique<lo6rs::CRuntimeDefinedClass>(
            lo6rs::CName{std::string(native->name().m_programmatic) + "Runtime",
                        std::string(native->name().m_human) + " Runtime"},
            native);
        child->implementMethod(
            "action",
            [](lo6rs::CObjectView, const std::vector<lo6rs::memory::any>&) -> lo6rs::memory::any {
                return 27;
            });
        if (native == &split::CDerived::staticClassInfo())
            child->implementMethod("bonus",
                                    [](lo6rs::CObjectView, const std::vector<lo6rs::memory::any>&)
                                        -> lo6rs::memory::any { return 11; });
        auto object = lo6rs::register_runtime_class(std::move(child)).create();
        if (dynamic_cast<split::CBase&>(*object).action() != 27 ||
            dynamic_cast<const split::CBase&>(*object).baseline() != expected_baseline)
            return 6;
        if (auto* derived = dynamic_cast<split::CDerived*>(object.get());
            derived && derived->bonus() != 11)
            return 7;
    }
    // A native descriptor must not replace an inherited runtime extension
    // with an ordinary reflected method of the same key.
    lo6rs::CClassInfo shadow(lo6rs::CName{"Shadow", "Shadow"}, &split::CBase::staticClassInfo());
    shadow.addMethod(lo6rs::CName{"baseline", "Shadow baseline"}, &split::CDerived::baseline,
                      lo6rs::integer_type<int>());
    bool rejected = false;
    try {
        lo6rs::detail::install_default_bridges<split::CDerived>(shadow);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    if (!rejected || shadow.generatedUnknownFactory() || shadow.generatedRuntimeFactory())
        return 8;
    const std::string tree = R"("Split Holder" { "Target" = "Future Split" { "Data" = 42; }; })";
    std::istringstream t(tree);
    auto restored = read_tree_permissive<split::CBase>(t, format<CText>());
    auto& target = *dynamic_cast<split::CHolder&>(*restored).target;
    if (target.action() != -1 || target.genericProperties().size() != 1)
        return 2;
    std::istringstream forest(tree);
    if (read_tree_section_permissive<split::CBase>(forest, tree.size(), format<CText>()).size() != 1)
        return 3;
    std::istringstream fields(R"({"Extra"=7;})");
    auto known = split::CBase::lo6rsMakeUnknown();
    read_object_permissive<split::CBase>(fields, *known, format<CText>());
    if (known->genericProperties().size() != 1)
        return 4;
    std::istringstream strict(tree);
    try {
        (void)read_tree_strict(strict, format<CText>());
        return 5;
    } catch (const CError&) {
    }
    std::istringstream existing("!");
    try {
        read_object_strict(existing, target, format<CText>());
        return 6;
    } catch (const CError&) {
        if (existing.peek() != '!')
            return 7;
    }
    std::cout << "split-TU unknown factory PASS\n";
}
