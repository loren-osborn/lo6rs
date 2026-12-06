#include "fixture.hpp"

void dynamic_properties() {
    configure_dynamic_properties({{"int", integer_type<int>()}, {"text", string_type()}});
    CEntry entry;
    entry.addDynamicProperty("Learned", "int", 12);
    entry.addDynamicProperty("Label", "text", std::string("repeat"));
    auto& f = default_binary_format();
    auto bytes = graph_bytes(f, entry);
    auto info = inspect(f, bytes);
    CHECK(info.m_dynamicTypes.size() == 2);
    auto g = load_graph(f, bytes);
    CHECK(g.root().dynamicProperty("Learned").m_value.get<int>() == 12);
    CHECK(g.root().dynamicProperty("Label").m_value.get<std::string>() == "repeat");
    auto cfg = CBinaryConfiguration::dictionary();
    cfg.m_describeType = [](const CType& t) -> std::optional<CBinaryTypeLayout> {
        if (t.nativeType() == typeid(int))
            return CBinaryTypeLayout{"incompatible-custom-int", {}, {}};
        return std::nullopt;
    };
    THROWS(load_graph(CCompiledBinaryFormat(cfg), bytes));
}
