#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
struct Base : CObject {
    LO6RS_DECLARE_CLASS_CUSTOM_BRIDGES(Base, CObject);
};
struct NativeOnly : CObject {
    LO6RS_DECLARE_CLASS_NO_BRIDGES(NativeOnly, CObject);
};
struct Holder : CObject {
    std::shared_ptr<Base> value;
    std::map<int, std::optional<std::shared_ptr<NativeOnly>>> native_only;
    LO6RS_DECLARE_CLASS(Holder, CObject);
};
LO6RS_BEGIN_CLASS(Base, "Base")
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(NativeOnly, "Native only")
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(Holder, "Holder")
LO6RS_PROPERTY(value, "Value", shared_object_type<Base>());
LO6RS_PROPERTY(native_only, "Native only",
               (map_type<int, std::optional<std::shared_ptr<NativeOnly>>>(
                   integer_type<int>(),
                   optional_type<std::shared_ptr<NativeOnly>>(shared_object_type<NativeOnly>()))));
LO6RS_END_CLASS()
int main() {
    using namespace serialization;
    Holder source;
    source.value = std::make_shared<Base>();
    source.native_only.emplace(7, std::make_shared<NativeOnly>());
    for (auto f : formats()) {
        std::stringstream tree, graph;
        write_tree(tree, source, *f);
        write_graph(graph, source, *f);
        auto tree_copy = read_tree_strict(tree, *f);
        auto graph_copy = read_graph_strict(graph, *f);
        if (!dynamic_cast<Holder&>(*tree_copy).value ||
            !dynamic_cast<Holder&>(graph_copy.root()).value ||
            !dynamic_cast<Holder&>(*tree_copy).native_only.at(7).value() ||
            !dynamic_cast<Holder&>(graph_copy.root()).native_only.at(7).value())
            return 1;
    }
    // Authoritative runtime classes must work without an unknown factory.
    auto definition = std::make_unique<CRuntimeDefinedClass>(CName{"RuntimeBase", "Runtime Base"},
                                                             &Base::staticClassInfo());
    definition->addRuntimeProperty(CName{"value", "Value"}, integer_type<int>());
    const auto* runtime =
        &register_runtime_class(std::move(definition), [](const CClassInfo& info) {
            return std::make_unique<CRuntimeDefined<Base>>(info);
        });
    source.value = std::dynamic_pointer_cast<Base>(memory::share(runtime->create()));
    for (auto f : formats()) {
        std::stringstream tree, graph;
        write_tree(tree, source, *f);
        write_graph(graph, source, *f);
        if (&dynamic_cast<Holder&>(*read_tree_strict(tree, *f)).value->classInfo() != runtime ||
            &dynamic_cast<Holder&>(read_graph_strict(graph, *f).root()).value->classInfo() !=
                runtime)
            return 2;
    }
    auto rejects = [](auto action, std::string_view message) {
        try {
            action();
        } catch (const CError& e) {
            if (std::string_view(e.what()).find(message) != std::string_view::npos)
                return true;
            std::cerr << "Unexpected rejection: " << e.what() << "\n";
        }
        return false;
    };
    std::istringstream unknown(R"("Holder" { "Value" = "Missing Base" {}; })");
    if (!rejects([&] { read_tree_strict(unknown, format<CText>()); }, "unknown"))
        return 3;
    source.value = std::make_shared<Base>();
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
    Base base;
    if (!rejects([&] { read_object_strict(unknown_field, base, format<CText>()); }, "unknown"))
        return 6;
    std::istringstream section(R"("Holder" { "Value" = "Missing Base" {}; })");
    if (!rejects([&] { read_tree_section_strict(section, section.str().size(), format<CText>()); },
                 "unknown"))
        return 7;
    CContext conflict;
    conflict.m_unknownClasses = UnknownClassPolicy::PRESERVE;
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
                                             NativeOnly::staticClassInfo());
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
