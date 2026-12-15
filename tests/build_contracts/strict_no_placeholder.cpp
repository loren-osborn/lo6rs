#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
struct CBase : CObject {
    LO6RS_DECLARE_CLASS_CUSTOM_BRIDGES(CBase, CObject);
};
struct CNativeOnly : CObject {
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CNativeOnly, CObject);
};
struct CHolder : CObject {
    std::shared_ptr<CBase> m_pValue;
    std::map<int, std::optional<std::shared_ptr<CNativeOnly>>> m_nativeOnly;
    LO6RS_DECLARE_CLASS(CHolder, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CBase, "Base", "Base")
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CNativeOnly, "NativeOnly", "Native only")
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CHolder, "Holder", "Holder")
LO6RS_PROPERTY_NAMED(m_pValue, "value", "Value", shared_object_type<CBase>());
LO6RS_PROPERTY_NAMED(m_nativeOnly, "native_only", "Native only",
                     (map_type<int, std::optional<std::shared_ptr<CNativeOnly>>>(
                         integer_type<int>(), optional_type<std::shared_ptr<CNativeOnly>>(
                                                  shared_object_type<CNativeOnly>()))));
LO6RS_END_CLASS()
int main() {
    using namespace serialization;
    CHolder source;
    source.m_pValue = std::make_shared<CBase>();
    source.m_nativeOnly.emplace(7, std::make_shared<CNativeOnly>());
    for (auto f_ptr : formats()) {
        std::stringstream tree, graph;
        write_tree(tree, source, *f_ptr);
        write_graph(graph, source, *f_ptr);
        auto tree_copy_ptr = read_tree_strict(tree, *f_ptr);
        auto graph_copy = read_graph_strict(graph, *f_ptr);
        if (!dynamic_cast<CHolder&>(*tree_copy_ptr).m_pValue ||
            !dynamic_cast<CHolder&>(graph_copy.root()).m_pValue ||
            !dynamic_cast<CHolder&>(*tree_copy_ptr).m_nativeOnly.at(7).value() ||
            !dynamic_cast<CHolder&>(graph_copy.root()).m_nativeOnly.at(7).value())
            return 1;
    }
    // Authoritative runtime classes must work without an unknown factory.
    auto definition_ptr = std::make_unique<CRuntimeDefinedClass>(
        CName{"RuntimeBase", "Runtime Base"}, &CBase::GetStaticClassInfo());
    definition_ptr->addRuntimeProperty(CName{"value", "Value"}, integer_type<int>());
    const auto* runtime_ptr =
        &register_runtime_class(std::move(definition_ptr), [](const CClassInfo& info) {
            return std::make_unique<CRuntimeDefined<CBase>>(info);
        });
    source.m_pValue = std::dynamic_pointer_cast<CBase>(memory::share(runtime_ptr->create()));
    for (auto f_ptr : formats()) {
        std::stringstream tree, graph;
        write_tree(tree, source, *f_ptr);
        write_graph(graph, source, *f_ptr);
        if (&dynamic_cast<CHolder&>(*read_tree_strict(tree, *f_ptr)).m_pValue->GetClassInfo() !=
                runtime_ptr ||
            &dynamic_cast<CHolder&>(read_graph_strict(graph, *f_ptr).root())
                    .m_pValue->GetClassInfo() != runtime_ptr)
            return 2;
    }
    auto rejects = [](auto action, std::string_view message) {
        try {
            action();
        } catch (const CLegacyException& e) {
            if (std::string_view(e.what()).find(message) != std::string_view::npos)
                return true;
            std::cerr << "Unexpected rejection: " << e.what() << "\n";
        }
        return false;
    };
    std::istringstream unknown(R"("Holder" { "Value" = "Missing Base" {}; })");
    if (!rejects([&] { read_tree_strict(unknown, format<CText>()); }, "unknown"))
        return 3;
    source.m_pValue = std::make_shared<CBase>();
    std::ostringstream known_graph;
    write_graph(known_graph, source, format<CText>());
    auto missing_graph = known_graph.str();
    const auto name = missing_graph.find("\"Base\"");
    if (name == std::string::npos)
        return 8;
    missing_graph.replace(name, 6, "\"Missing Base\"");
    std::istringstream unknown_graph(missing_graph);
    if (!rejects([&] { read_graph_strict(unknown_graph, format<CText>()); }, "unknown"))
        return 5;
    std::istringstream unknown_field(R"({"Extra"=42;})");
    CBase base;
    if (!rejects([&] { read_object_strict(unknown_field, base, format<CText>()); }, "unknown"))
        return 6;
    std::istringstream section(R"("Holder" { "Value" = "Missing Base" {}; })");
    if (!rejects([&] { read_tree_section_strict(section, section.str().size(), format<CText>()); },
                 "unknown"))
        return 7;
    CContext conflict;
    conflict.policy().m_unknownClasses = UnknownClassPolicy::PRESERVE;
    std::istringstream untouched("!");
    if (!rejects([&] { read_tree_strict(untouched, format<CText>(), conflict); }, "strict") ||
        untouched.peek() != '!')
        return 4;
    // Dynamic inference of a strict-only target fails safely, without a link dependency.
    CContext recovery;
    std::istringstream missing(R"("Missing Native" {})");
    if (!rejects(
            [&] {
                (void)read_tree_permissive<>(missing, format<CText>(), recovery,
                                             CNativeOnly::GetStaticClassInfo());
            },
            "factory"))
        return 9;
    // A recovery-only descriptor is not an authoritative destination even
    // before it has received its unresolved logical name and opaque fields.
    CUnknownObject unresolved;
    std::istringstream unresolved_input("{}");
    if (!rejects([&] { read_object_strict(unresolved_input, unresolved, format<CText>()); },
                 "authoritative") ||
        unresolved_input.peek() != '{') {
        std::cerr << "strict reader accepted a recovery-only descriptor\n";
        return 10;
    }
    std::cout << "strict-only native pointer round trip PASS\n";
}
