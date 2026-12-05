#include "fixture.hpp"

void dynamic_properties() {
    configure_dynamic_properties({{"int", integer_type<int>()}, {"text", string_type()}});
    Entry entry;
    entry.add_dynamic_property("Learned", "int", 12);
    entry.add_dynamic_property("Label", "text", std::string("repeat"));
    auto& f = default_binary_format();
    auto bytes = graph_bytes(f, entry);
    auto info = inspect(f, bytes);
    CHECK(info.dynamic_types.size() == 2);
    auto g = load_graph(f, bytes);
    CHECK(g.root().dynamic_property("Learned").value.get<int>() == 12);
    CHECK(g.root().dynamic_property("Label").value.get<std::string>() == "repeat");
    auto cfg = CBinaryConfiguration::dictionary();
    cfg.describe_type = [](const CType& t) -> std::optional<CBinaryTypeLayout> {
        if (t.native_type() == typeid(int))
            return CBinaryTypeLayout{"incompatible-custom-int", {}, {}};
        return std::nullopt;
    };
    THROWS(load_graph(CCompiledBinaryFormat(cfg), bytes));
}
