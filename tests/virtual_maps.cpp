#include <lo6rs/maps.hpp>
#include <lo6rs/lo6rs.hpp>
#include <sstream>
#include <stdexcept>
namespace lo6rs_test_virtual_maps {
using namespace lo6rs;
struct CMapHolder : CObject {
    CMap<int, int> m_scores{integer_type<int>(1, 9), integer_type<int>(0, 10), {{1, 4}, {3, 5}}};
    LO6RS_DECLARE_CLASS(CMapHolder, CObject);
};
LO6RS_BEGIN_CLASS(CMapHolder, "Map holder")
LO6RS_PROPERTY(m_scores, "Scores",
               map_value_type(integer_type<int>(1, 9), integer_type<int>(0, 10)));
LO6RS_END_CLASS()
struct CMapGraphHolder : CObject {
    CMap<int, std::shared_ptr<CColor>> m_references{integer_type<int>(),
                                                    shared_object_type<CColor>()};
    CMap<int, CColor> m_embedded{integer_type<int>(), object_type<CColor>()};
    LO6RS_DECLARE_CLASS(CMapGraphHolder, CObject);
};
LO6RS_BEGIN_CLASS(CMapGraphHolder, "Map graph holder")
LO6RS_PROPERTY(m_references, "References",
               map_value_type(integer_type<int>(), shared_object_type<CColor>()));
LO6RS_PROPERTY(m_embedded, "Embedded", map_value_type(integer_type<int>(), object_type<CColor>()));
LO6RS_END_CLASS()
namespace {
void check(bool condition) {
    if (!condition)
        throw std::runtime_error("virtual map check failed");
}
template <class Action> void reject(Action action) {
    try {
        action();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error("invalid map operation accepted");
}
template <class Map> concept AcceptsStringKey = requires(Map& map) {
    map.set(std::string("x"), 1);
};
static_assert(!AcceptsStringKey<CMap<int, int>>);
static_assert(std::is_abstract_v<CVirtualMap>);
void map_access() {
    auto key_ptr = integer_type<int>(1, 9);
    auto mapped_ptr = integer_type<int>(0, 10);
    CMap<int, int> map(key_ptr, mapped_ptr, {{3, 5}, {1, 5}});
    CVirtualMap& view = map;
    check(map.contains(1) && map.get(1) == 5);
    check(map.trySet(2, 7).hasValue() && map.get(2) == 7);
    check(map.trySet(2, 11).encounteredError() && map.get(2) == 7);
    check(map.trySet(0, 1).encounteredError() && map.size() == 3);
    check(map.tryRename(2, 1).encounteredError() && map.get(2) == 7);
    check(map.tryRename(2, 4).hasValue() && map.get(4) == 7);
    check(map.tryErase(4).hasValue() && map.tryErase(4).encounteredError());
    check(map.tryRename(4, 5).encounteredError());
    reject([&] { view.setUntyped(3, std::string("wrong")); });
    check(map.get(3) == 5);
    check(view.size() == 2 && view.orderedKeys());
    check(view.keyType().equals(*key_ptr) && view.mappedType().equals(*mapped_ptr));
    auto entries = view.entriesUntyped();
    check(entries.size() == 2 && memory::any_cast<int>(entries.front().first) == 1);
    check(view.containsUntyped(3) && !view.containsUntyped(2));
    check(memory::any_cast<int>(view.getUntyped(3)) == 5);
    view.setUntyped(3, 6);
    view.setUntyped(2, 4);
    check(map.at(3) == 6 && map.at(2) == 4 && map.size() == 3);
    reject([&] { view.setUntyped(0, 1); });
    reject([&] { view.setUntyped(3, 11); });
    reject([&] { view.setUntyped(std::string("3"), 1); });
    reject([&] { view.renameUntyped(3, 2); });
    reject([&] { view.renameUntyped(9, 8); });
    reject([&] { view.eraseUntyped(9); });
    reject([&] { (void)view.getUntyped(9); });
    check(map.size() == 3 && map.at(3) == 6);
    view.renameUntyped(3, 3);
    view.renameUntyped(3, 8);
    check(!view.containsUntyped(3) && map.at(8) == 6);
    view.eraseUntyped(2);
    check(map.size() == 2 && !view.containsUntyped(2));
    auto copy = map;
    copy.set(8, 7);
    check(map.at(8) == 6 && copy.at(8) == 7);
    reject([&] { CMap<int, int> invalid(key_ptr, mapped_ptr, {{0, 1}}); });
    reject([&] { CMap<int, int> invalid({}, mapped_ptr); });
}
void reflected_map() {
    using namespace serialization;
    auto key_ptr = integer_type<int>(1, 9);
    auto mapped_ptr = integer_type<int>(0, 10);
    auto descriptor_ptr = map_value_type(key_ptr, mapped_ptr);
    auto native_ptr =
        map_type<int, int, std::less<int>, CMap<int, int>::NativeStorage::allocator_type>(
            key_ptr, mapped_ptr);
    CMapHolder source;
    source.m_scores.set(2, 8);
    check(descriptor_ptr->kind() == TypeKind::ASSOCIATIVE && descriptor_ptr->orderedKeys());
    check(descriptor_ptr->keyType()->equals(*key_ptr) &&
          descriptor_ptr->mappedType()->equals(*mapped_ptr));
    auto entries = descriptor_ptr->entries(source.m_scores);
    check(memory::any_cast<CMap<int, int>>(descriptor_ptr->composeEntries(entries)).values() ==
          source.m_scores.values());
    entries.push_back(entries.front());
    reject([&] { (void)descriptor_ptr->composeEntries(entries); });
    for (auto format_ptr : formats()) {
        std::stringstream bytes, native;
        descriptor_ptr->write(bytes, &source.m_scores, *format_ptr, {});
        native_ptr->write(native, &source.m_scores.values(), *format_ptr, {});
        check(bytes.str() == native.str());
        auto decoded =
            memory::any_cast<CMap<int, int>>(descriptor_ptr->readDefault(bytes, *format_ptr, {}));
        check(decoded.values() == source.m_scores.values());
        auto original = decoded.values();
        for (std::size_t i = 0; i < native.str().size(); ++i) {
            std::istringstream truncated(native.str().substr(0, i));
            reject([&] { descriptor_ptr->read(truncated, &decoded, *format_ptr, {}); });
            check(decoded.values() == original);
        }
        CContext limit;
        limit.limits().m_maxCollection = 2;
        std::istringstream limited(native.str());
        reject([&] { descriptor_ptr->read(limited, &decoded, *format_ptr, limit); });
        check(decoded.values() == original);
        std::stringstream object_bytes;
        write_object(object_bytes, source, *format_ptr);
        CMapHolder target;
        read_object(object_bytes, target, *format_ptr);
        check(target.m_scores.values() == source.m_scores.values());
    }
    CMap<int, int> different(integer_type<int>(0, 9), mapped_ptr);
    reject([&] { descriptor_ptr->validate(&different); });
    std::istringstream duplicate("[[1;2;];[1;3;];]");
    auto original = source.m_scores.values();
    reject([&] { descriptor_ptr->read(duplicate, &source.m_scores, format<CText>(), {}); });
    check(source.m_scores.values() == original);
    CMap<int, int> defaults;
    defaults.set(3, 5);
    std::stringstream raw;
    CCodec<CMap<int, int>, CWire>::write(raw, defaults, {});
    check(CCodec<CMap<int, int>, CWire>::read(raw, {}).values() == defaults.values());
    std::ostringstream constrained;
    reject([&] { CCodec<CMap<int, int>, CWire>::write(constrained, source.m_scores, {}); });
    check(constrained.str().empty());
    editor::CSession session;
    session.select(source);
    session.setMapEntry("m_scores", 1, 7);
    check(source.m_scores.at(1) == 7 && session.undo() && source.m_scores.at(1) == 4);
    session.renameMapKey("m_scores", 1, 9);
    check(source.m_scores.at(9) == 4 && session.undo() && source.m_scores.at(1) == 4);
    reject([&] { session.setMapEntry("m_scores", 1, 11); });
    scripting::CSession script;
    auto token = script.bind(source);
    script.set(token, "m_scores", scripting::Array{scripting::CValue{scripting::Array{2.0, 6.0}}});
    check(source.m_scores.size() == 1 && source.m_scores.at(2) == 6);
    reject([&] {
        script.set(token, "m_scores",
                   scripting::Array{scripting::Array{2.0, 3.0}, scripting::Array{2.0, 4.0}});
    });
    check(source.m_scores.size() == 1 && source.m_scores.at(2) == 6);
}
void graph_and_metadata() {
    using namespace serialization;
    configure_dynamic_properties({{"text", string_type()}});
    CMapGraphHolder source;
    auto shared_ptr = std::make_shared<CColor>(1, 2, 3, 4);
    shared_ptr->addDynamicProperty("Label", "text", std::string("shared"));
    source.m_references.set(1, shared_ptr);
    source.m_references.set(2, shared_ptr);
    CColor color{4, 5, 6, 7};
    color.addDynamicProperty("Label", "text", std::string("embedded"));
    source.m_embedded.set(7, color);
    for (auto format_ptr : formats()) {
        std::stringstream bytes;
        write_graph(bytes, source, *format_ptr);
        auto graph = read_graph(bytes, *format_ptr);
        const auto* target_ptr = object_cast<const CMapGraphHolder>(&graph.root());
        check(target_ptr != nullptr);
        const auto& target = *target_ptr;
        check(target.m_references.at(1) == target.m_references.at(2));
        check(*target.m_references.at(1) == *shared_ptr);
        check(target.m_references.at(1)->dynamicProperty("Label").m_value.get<std::string>() ==
              "shared");
        check(target.m_embedded.at(7) == color);
        check(target.m_embedded.at(7).dynamicProperty("Label").m_value.get<std::string>() ==
              "embedded");
        std::ostringstream tree;
        reject([&] { write_tree(tree, source, *format_ptr); });
    }
    CSerializationRegistry registry;
    for (auto mode : {DefaultSerializationTypes::TEXT, DefaultSerializationTypes::BINARY,
                      DefaultSerializationTypes::WIRE}) {
        std::stringstream bytes;
        registry.lookup(mode)->writeGraph(bytes, source);
        auto graph = registry.lookup(mode)->readGraph(bytes);
        const auto* target_ptr = object_cast<const CMapGraphHolder>(&graph.root());
        check(target_ptr != nullptr);
        const auto& target = *target_ptr;
        check(target.m_references.at(1) == target.m_references.at(2));
        check(target.m_embedded.at(7).dynamicProperty("Label").m_value.get<std::string>() ==
              "embedded");
    }
}
} // namespace
int run() {
    map_access();
    reflected_map();
    graph_and_metadata();
    return 0;
}

} // namespace lo6rs_test_virtual_maps

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_virtual_maps::run();
}
#endif
