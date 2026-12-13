#include <lo6rs/lists.hpp>
#include <lo6rs/catalogs.hpp>
#include <lo6rs/serialization.hpp>
#include <lo6rs/point.hpp>
#include <sstream>
#include <stdexcept>
namespace lo6rs_test_virtual_lists {
using namespace lo6rs;
struct CListHolder : CObject {
    CFixedList<int, 2> m_fixed{integer_type<int>(1, 9), {2, 3}};
    CVariableList<int> m_variable{integer_type<int>(1, 9), {4, 5}};
    LO6RS_DECLARE_CLASS(CListHolder, CObject);
};
LO6RS_BEGIN_CLASS(CListHolder, "List Holder")
LO6RS_PROPERTY(m_fixed, "Fixed", (fixed_list_type<int, 2>(integer_type<int>(1, 9))));
LO6RS_PROPERTY(m_variable, "Variable", variable_list_type<int>(integer_type<int>(1, 9)));
LO6RS_END_CLASS()
namespace {
void check(bool ok) {
    if (!ok)
        throw std::runtime_error("virtual list check failed");
}
template <class F> void reject(F fn) {
    try {
        fn();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error("invalid list operation accepted");
}
struct CTag {};
struct CResourceTag {
    using Dependencies = resources::CDependencies<>;
};
static_assert(std::derived_from<CList<int>, CVirtualList>);
static_assert(std::derived_from<resources::CResourceList, CVirtualList>);
static_assert(std::derived_from<CFixedList<int, 2>, CVirtualList>);
static_assert(std::derived_from<CVariableList<int>, CVirtualList>);
void positional() {
    auto element_ptr = integer_type<int>(1, 9);
    const auto registry_count = list_registry().size();
    CFixedList<int, 2> fixed(element_ptr, {2, 3});
    CVariableList<int> variable(element_ptr, {4, 5});
    CVirtualList& view = fixed;
    check(view.indexSemantics() == ListIndexSemantics::POSITIONAL);
    check(view.fixedExtent() == 2 && view.size() == 2 && view.editable());
    check(view.elementType().equals(*element_ptr));
    check(view.ids() == std::vector<std::int32_t>({0, 1}));
    check(memory::any_cast<int>(view.copyItem(1)) == 3);
    view.assignItem(1, 8);
    check(fixed.at(1) == 8);
    reject([&] { view.assignItem(1, 10); });
    reject([&] { view.assignItem(1, std::string("bad")); });
    reject([&] { view.assignItem(-1, 2); });
    reject([&] { view.eraseId(0); });
    reject([&] { view.insertAt(0, 2); });
    check(fixed.at(1) == 8 && fixed.size() == 2);
    CVirtualList& dynamic = variable;
    check(!dynamic.fixedExtent() && dynamic.canInsertAt() && dynamic.canErase());
    dynamic.insertAt(1, 7);
    check(variable.at(1) == 7 && variable.at(2) == 5);
    dynamic.eraseId(0);
    check(variable.at(0) == 7 && variable.size() == 2);
    reject([&] { dynamic.insertAt(3, 2); });
    reject([&] { dynamic.insertAt(1, 0); });
    reject([&] { dynamic.eraseId(-1); });
    check(variable.size() == 2 && variable.at(0) == 7);
    auto copy = variable;
    copy.assignItem(0, 3);
    check(variable.at(0) == 7 && copy.at(0) == 3);
    check(list_registry().size() == registry_count);
    CFixedList<bool, 2> flags(value_type<bool>(), {true, false});
    flags.assignItem(1, true);
    check(flags.at(1));
    CFixedList<int, 2> defaults(element_ptr);
    check(defaults.at(0) >= 1 && defaults.at(1) >= 1);
    reject([&] { CVariableList<int> invalid({}, {2}); });
    reject([&] { CFixedList<int, 2> invalid(element_ptr, {2, 0}); });
    CFixedList<int, 0> empty(element_ptr, {});
    check(empty.ids().empty() && empty.fixedExtent() == 0);
    reject([&] { (void)empty.copyItem(0); });
}
void reflected() {
    auto element_ptr = integer_type<int>(1, 9);
    auto fixed_ptr = fixed_list_type<int, 2>(element_ptr);
    auto variable_ptr = variable_list_type<int>(element_ptr);
    CFixedList<int, 2> fixed(element_ptr, {2, 3});
    CVariableList<int> variable(element_ptr, {4, 5});
    check(fixed_ptr->fixedExtent() == 2 && !variable_ptr->fixedExtent());
    check(fixed_ptr->elementType()->equals(*element_ptr));
    check(variable_ptr->elementCount(&variable) == 2);
    check(*static_cast<const int*>(variable_ptr->elementAddress(&variable, 1)) == 5);
    auto composed = memory::any_cast<CVariableList<int>>(variable_ptr->compose({2, 7}));
    check(composed.at(1) == 7);
    reject([&] { (void)fixed_ptr->compose({2}); });
    reject([&] { (void)variable_ptr->compose({0}); });
    auto native_fixed_ptr = array_type<int, 2>(element_ptr);
    auto native_variable_ptr = sequence_type<int, memory::CAllocator<int>>(element_ptr);
    serialization::CContext context;
    for (auto format_ptr : serialization::formats()) {
        std::stringstream wrapped, native;
        fixed_ptr->write(wrapped, &fixed, *format_ptr, context);
        native_fixed_ptr->write(native, &fixed.values(), *format_ptr, context);
        check(wrapped.str() == native.str());
        auto fixed_next = memory::any_cast<CFixedList<int, 2>>(
            fixed_ptr->readDefault(wrapped, *format_ptr, context));
        check(fixed_next.at(0) == 2 && fixed_next.at(1) == 3);
        std::stringstream wrapped_variable, native_variable;
        variable_ptr->write(wrapped_variable, &variable, *format_ptr, context);
        native_variable_ptr->write(native_variable, &variable.values(), *format_ptr, context);
        check(wrapped_variable.str() == native_variable.str());
        auto next = memory::any_cast<CVariableList<int>>(
            variable_ptr->readDefault(wrapped_variable, *format_ptr, context));
        check(next.at(0) == 4 && next.at(1) == 5);
        const auto bytes = native_variable.str();
        std::stringstream truncated(bytes.substr(0, bytes.size() - 1));
        reject([&] { variable_ptr->read(truncated, &variable, *format_ptr, context); });
        check(variable.size() == 2 && variable.at(0) == 4 && variable.at(1) == 5);
        auto limited = context;
        limited.limits().m_maxCollection = 1;
        std::stringstream too_many(bytes);
        reject([&] { variable_ptr->read(too_many, &variable, *format_ptr, limited); });
        check(variable.size() == 2);
    }
    CVariableList<int> mismatched(integer_type<int>(0, 10), {2});
    reject([&] { variable_ptr->validate(&mismatched); });
    variable.at(0) = 0;
    reject([&] { variable_ptr->validate(&variable); });
}
void point_list() {
    using Point = CPoint<std::int32_t>;
    configure_dynamic_properties({{"text", string_type()}});
    auto element_ptr = object_type<Point>();
    auto descriptor_ptr = variable_list_type<Point>(element_ptr);
    Point point(1, 2);
    point.addDynamicProperty("Label", "text", std::string("Corner"));
    CVariableList<Point> vertices(element_ptr, {point, Point(3, 4)});
    for (auto format_ptr : serialization::formats()) {
        std::stringstream bytes;
        serialization::CContext context;
        descriptor_ptr->write(bytes, &vertices, *format_ptr, context);
        auto decoded = memory::any_cast<CVariableList<Point>>(
            descriptor_ptr->readDefault(bytes, *format_ptr, context));
        check(decoded.size() == 2 && decoded.at(0) == point && decoded.at(1) == Point(3, 4));
        check(decoded.at(0).dynamicProperty("Label").m_value.get<std::string>() == "Corner");
    }
}
void native_codec() {
    using List = CVariableList<int>;
    using Codec = serialization::CCodec<List, serialization::CWire>;
    List values(value_type<int>(), {1, 2});
    serialization::CContext context;
    std::stringstream bytes;
    Codec::write(bytes, values, context);
    auto decoded = Codec::read(bytes, context);
    check(decoded.values() == values.values());
    List constrained(integer_type<int>(1, 9), {2});
    std::ostringstream out;
    reject([&] { Codec::write(out, constrained, context); });
    check(out.str().empty());
}
void reflected_object() {
    CListHolder source;
    source.m_fixed.assignItem(0, 8);
    source.m_variable.insertAt(1, 7);
    for (auto format_ptr : serialization::formats()) {
        std::stringstream bytes;
        serialization::write_object(bytes, source, *format_ptr);
        CListHolder target;
        serialization::read_object(bytes, target, *format_ptr);
        check(target.m_fixed.at(0) == 8 && target.m_fixed.at(1) == 3);
        check(target.m_variable.size() == 3 && target.m_variable.at(1) == 7);
    }
}
void resource_view() {
    resources::DynamicResourceList<int, CResourceTag> catalog({"local_assets", "Local Assets"});
    int loads = 0;
    auto first = catalog.appendNamed("first", [&] {
        ++loads;
        return std::make_unique<int>(4);
    });
    CVirtualList& view = catalog;
    check(view.indexSemantics() == ListIndexSemantics::STABLE_SLOTS);
    check(view.size() == 1 && view.validId(first) && !view.editable() && !view.canErase());
    check(view.ids() == std::vector<std::int32_t>{first});
    check(view.itemAddress(first) != nullptr && loads == 0 && catalog.count(first) == 0);
    reject([&] { view.eraseId(first); });
    catalog.erase(first);
    check(!view.validId(first) && view.size() == 0);
    check(catalog.appendNamed("first", [] { return std::make_unique<int>(9); }) == first);
    check(loads == 0 && !catalog.resident(first));
}
void named() {
    CList<int, CTag> named({"local", "Local"}, integer_type<int>(0, 10), true,
                           ListRegistration::CONTEXT_LOCAL);
    CVirtualList& view = named;
    check(view.indexSemantics() == ListIndexSemantics::STABLE_SLOTS);
    auto first = named.insert({"a", "A"}, 1);
    auto second = named.insert({"b", "B"}, 2);
    view.eraseId(first.value());
    check(view.size() == 1 && !view.validId(first.value()) && view.validId(second.value()));
    check(view.canErase() && !view.canInsertAt());
    reject([&] { view.insertAt(0, 2); });
    check(memory::any_cast<int>(view.copyItem(second.value())) == 2);
    check(list_list().indexSemantics() == ListIndexSemantics::POSITIONAL);
}
} // namespace
int run() {
    positional();
    named();
    reflected();
    reflected_object();
    resource_view();
    native_codec();
    point_list();
    return 0;
}

} // namespace lo6rs_test_virtual_lists

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_virtual_lists::run();
}
#endif
