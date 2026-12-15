#include "unknown_shared.hpp"
#include <lo6rs/graph.hpp>
#include <lo6rs/tree.hpp>
#include <iostream>
using namespace lo6rs::serialization;
int main() {
    auto factory_ptr = &split::CBase::lo6rsMakeUnknown;
    if (!factory_ptr)
        return 2;
    CContext c;
    c.policy().m_unknownClasses = UnknownClassPolicy::PRESERVE;
    std::istringstream s(
        R"({"Classes"=[2;"Split Holder";"Future Split";];"Objects"=[2;{"Target"="2";};{"Data"=42;};];})");
    auto graph = read_graph_permissive<split::CBase>(s, format<CLegacyText>(), c);
    auto& root = dynamic_cast<split::CHolder&>(graph.root());
    if (!root.m_pTarget || root.m_pTarget->action() != -1 ||
        root.m_pTarget->genericProperties().size() != 1)
        return 1;
    auto definition_ptr = std::make_unique<lo6rs::CRuntimeDefinedClass>(
        lo6rs::CName{"RuntimeSplit", "Runtime Split"}, &split::CBase::GetStaticClassInfo());
    definition_ptr->implementMethod(
        "action",
        [](lo6rs::CObjectView, const std::vector<lo6rs::memory::any>&) -> lo6rs::memory::any {
            return 19;
        });
    auto runtime_ptr = lo6rs::register_runtime_class(std::move(definition_ptr)).create();
    if (dynamic_cast<split::CBase&>(*runtime_ptr).action() != 19)
        return 3;
    // Inherited signatures are neither re-registered nor silently omitted.
    for (auto* native_ptr :
         {&split::CDerived::GetStaticClassInfo(), &split::CInheritedOnly::GetStaticClassInfo()}) {
        if (&native_ptr->method("action") != &split::CBase::GetStaticClassInfo().method("action"))
            return 4;
        const auto expected_baseline = native_ptr == &split::CDerived::GetStaticClassInfo() ? 8 : 3;
        auto unknown_ptr = lo6rs::detail::make_unknown(*native_ptr);
        if (dynamic_cast<split::CBase&>(*unknown_ptr).action() != -1 ||
            dynamic_cast<const split::CBase&>(*unknown_ptr).baseline() != expected_baseline ||
            &unknown_ptr->GetClassInfo() != native_ptr)
            return 5;
        auto child_ptr = std::make_unique<lo6rs::CRuntimeDefinedClass>(
            lo6rs::CName{std::string(native_ptr->name().m_programmatic) + "Runtime",
                         std::string(native_ptr->name().m_human) + " Runtime"},
            native_ptr);
        child_ptr->implementMethod(
            "action",
            [](lo6rs::CObjectView, const std::vector<lo6rs::memory::any>&) -> lo6rs::memory::any {
                return 27;
            });
        if (native_ptr == &split::CDerived::GetStaticClassInfo())
            child_ptr->implementMethod(
                "bonus",
                [](lo6rs::CObjectView,
                   const std::vector<lo6rs::memory::any>&) -> lo6rs::memory::any { return 11; });
        auto object_ptr = lo6rs::register_runtime_class(std::move(child_ptr)).create();
        if (dynamic_cast<split::CBase&>(*object_ptr).action() != 27 ||
            dynamic_cast<const split::CBase&>(*object_ptr).baseline() != expected_baseline)
            return 6;
        if (auto* derived_ptr = dynamic_cast<split::CDerived*>(object_ptr.get());
            derived_ptr && derived_ptr->bonus() != 11)
            return 7;
    }
    // A native descriptor must not replace an inherited runtime extension
    // with an ordinary reflected method of the same key.
    lo6rs::CClassInfo shadow(lo6rs::CName{"Shadow", "Shadow"}, &split::CBase::GetStaticClassInfo());
    shadow.addMethod(lo6rs::CName{"baseline", "Shadow baseline"}, &split::CDerived::baseline,
                     lo6rs::integer_type<int>());
    bool rejected_bool = false;
    try {
        lo6rs::detail::install_default_bridges<split::CDerived>(shadow);
    } catch (const std::invalid_argument&) {
        rejected_bool = true;
    }
    if (!rejected_bool || shadow.generatedUnknownFactory() || shadow.generatedRuntimeFactory())
        return 8;
    const std::string tree = R"("Split Holder" { "Target" = "Future Split" { "Data" = 42; }; })";
    std::istringstream t(tree);
    auto restored_ptr = read_tree_permissive<split::CBase>(t, format<CText>());
    auto& target = *dynamic_cast<split::CHolder&>(*restored_ptr).m_pTarget;
    if (target.action() != -1 || target.genericProperties().size() != 1)
        return 2;
    std::istringstream forest(tree);
    if (read_tree_section_permissive<split::CBase>(forest, tree.size(), format<CText>()).size() !=
        1)
        return 3;
    std::istringstream fields(R"({"Extra"=7;})");
    auto known_ptr = split::CBase::lo6rsMakeUnknown();
    read_object_permissive<split::CBase>(fields, *known_ptr, format<CText>());
    if (known_ptr->genericProperties().size() != 1)
        return 4;
    std::istringstream strict(tree);
    try {
        (void)read_tree_strict(strict, format<CText>());
        return 5;
    } catch (const CLegacyException&) {
    }
    std::istringstream existing("!");
    try {
        read_object_strict(existing, target, format<CText>());
        return 6;
    } catch (const CLegacyException&) {
        if (existing.peek() != '!')
            return 7;
    }
    std::cout << "split-TU unknown factory PASS\n";
}
