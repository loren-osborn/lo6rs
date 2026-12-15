#include <lo6rs/lo6rs.hpp>
#include <lo6rs/self_reflection.hpp>
#include <lo6rs/configured_stream.hpp>
#include <lo6rs/text_runtime_schema.hpp>
#include <iostream>
#include <sstream>
#include <source_location>

namespace lo6rs_test_asset_catalogs {

using namespace lo6rs;
using namespace lo6rs::resources;
using namespace lo6rs::serialization;

namespace {
void check(bool condition_bool, std::source_location location = std::source_location::current()) {
    if (!condition_bool)
        throw std::runtime_error("asset catalog assertion failed at line " +
                                 std::to_string(location.line()));
}
template <class F> void rejects(F action) {
    try {
        action();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error("expected catalog rejection");
}
struct CTag {
    using Dependencies = CDependencies<>;
};
using Catalog = DynamicResourceList<int, CTag>;
Catalog& native_catalog() {
    static Catalog list({"items", "Items"});
    return list;
}
using Ref = CResourceIndex<native_catalog, true>;
using Required = CResourceIndex<native_catalog>;
struct CAsset : CObject {
    Ref m_item;
    Required m_required;
    LO6RS_DECLARE_CLASS(CAsset, CObject);
};
LO6RS_BEGIN_CLASS(CAsset, "Asset")
LO6RS_RESOURCE_PROPERTY(m_item, "Item");
LO6RS_RESOURCE_PROPERTY(m_required, "Required");
LO6RS_END_CLASS()
std::shared_ptr<Catalog> make_catalog(int value, bool reverse_bool) {
    auto list_ptr = std::make_shared<Catalog>(CName{"items", "Items"}, Catalog::Edges{},
                                              CAsciibetical{}, ListRegistration::CONTEXT_LOCAL);
    auto add = [&](const char* name_ptr, int payload) {
        list_ptr->append({name_ptr, name_ptr},
                         [payload] { return std::make_unique<int>(payload); });
    };
    if (reverse_bool) {
        add("second", value + 1);
        add("first", value);
    } else {
        add("first", value);
        add("second", value + 1);
    }
    return list_ptr;
}
struct CNameTag {};
using NamedList = CList<std::string, CNameTag>;
NamedList& native_names() {
    static NamedList list({"names", "Names"});
    return list;
}
using NameRef = CContextListIndex<CNameTag>;
struct CNamedAsset : CObject {
    NameRef m_name;
    LO6RS_DECLARE_CLASS(CNamedAsset, CObject);
};
LO6RS_BEGIN_CLASS(CNamedAsset, "Named Asset")
LO6RS_PROPERTY(m_name, "Name", contextual_list_item_type(&native_names));
LO6RS_END_CLASS()
void check_catalog_binding_types() {
    serialization::detail::CCatalogBindings bindings;
    auto catalog_ptr = make_catalog(1, false);
    auto names_ptr = std::make_shared<NamedList>(CName{"names", "Names"}, value_type<std::string>(),
                                                 true, ListRegistration::CONTEXT_LOCAL);
    check(!bindings.find<Catalog>() && !bindings.find<NamedList>());
    using Result = serialization::detail::CCatalogBindings::BindResult;
    check(bindings.tryBind(std::shared_ptr<Catalog>{}) == Result::NULL_CATALOG);
    check(!bindings.find<Catalog>());
    rejects([&] { bindings.bind(std::shared_ptr<Catalog>{}); });
    check(bindings.tryBind(catalog_ptr) == Result::SUCCESS);
    check(bindings.find<Catalog>() == catalog_ptr && !bindings.find<NamedList>());
    bindings.bind(names_ptr);
    check(bindings.tryBind(catalog_ptr) == Result::DUPLICATE_TYPE);
    rejects([&] { bindings.bind(catalog_ptr); });
    check(bindings.find<Catalog>() == catalog_ptr && bindings.find<NamedList>() == names_ptr);
    CAssetContext asset;
    check(asset.tryBindCatalog(std::shared_ptr<Catalog>{}).encounteredError());
    check(asset.tryBindCatalog(catalog_ptr).hasValue());
    check(asset.tryBindCatalog(make_catalog(2, false)).encounteredError());
    check(asset.catalog<Catalog>() == catalog_ptr);
    auto frozen = asset.tryFreeze();
    check(frozen.hasValue() && frozen.value()->catalog<Catalog>() == catalog_ptr);
    check(frozen.value()->tryBindCatalog(names_ptr).encounteredError());
    check(!frozen.value()->catalog<NamedList>());

}
void check_named_lists() {
    auto a_ptr = std::make_shared<NamedList>(CName{"names", "Names"}, value_type<std::string>(),
                                             true, ListRegistration::CONTEXT_LOCAL);
    auto b_ptr = std::make_shared<NamedList>(CName{"names", "Names"}, value_type<std::string>(),
                                             true, ListRegistration::CONTEXT_LOCAL);
    a_ptr->insert({"same", "Same"}, "a");
    b_ptr->insert({"other", "Other"}, "other");
    b_ptr->insert({"same", "Same"}, "b");
    CContext a, b;
    a.knowledge().m_pAssetContext = std::make_shared<CAssetContext>();
    b.knowledge().m_pAssetContext = std::make_shared<CAssetContext>();
    a.knowledge().m_pAssetContext->bindCatalog(a_ptr);
    b.knowledge().m_pAssetContext->bindCatalog(b_ptr);
    CNamedAsset x, y;
    const auto& f = format<CText>();
    std::istringstream left(R"({"Name"="Same";})"), right(R"({"Name"="Same";})");
    read_object(left, x, f, a);
    read_object(right, y, f, b);
    check(x.m_name.value() == 0 && y.m_name.value() == 1);
    // Bare native serialization must not discard contextual catalog identity.
    auto bare_ptr = value_type<NameRef>();
    auto& type = x.GetClassInfo().property("m_name").type();
    // Exact value and tag both matter, even when names and indices match.
    auto wrong_value_ptr = std::make_shared<CList<int, CNameTag>>(
        CName{"names", "Names"}, value_type<int>(), true, ListRegistration::CONTEXT_LOCAL);
    auto wrong_tag_ptr = std::make_shared<CList<std::string, CTag>>(
        CName{"names", "Names"}, value_type<std::string>(), true, ListRegistration::CONTEXT_LOCAL);
    wrong_value_ptr->insert({"same", "Same"}, 1);
    wrong_tag_ptr->insert({"same", "Same"}, "wrong");
    for (const std::shared_ptr<CListBase>& wrong_ptr :
         {std::shared_ptr<CListBase>(wrong_value_ptr), std::shared_ptr<CListBase>(wrong_tag_ptr)}) {
        NameRef wrong(0, wrong_ptr);
        rejects([&] { type.validate(&wrong); });
        rejects([&] { (void)type.dereference(&wrong); });
    }
    check(!a_ptr->retentionInfo(0));
    for (auto id : native_catalog().ids()) {
        auto retention = native_catalog().retentionInfo(id);
        check(retention && retention->m_count == native_catalog().count(id) &&
              retention->m_bResident == native_catalog().resident(id));
    }
    auto original = y.m_name;
    for (auto* format_ptr : formats()) {
        std::istringstream raw("unconsumed");
        rejects([&] { bare_ptr->read(raw, &y.m_name, *format_ptr, b); });
        check(raw.tellg() == std::streampos(0) && y.m_name == original);
        std::ostringstream output;
        rejects([&] { bare_ptr->write(output, &y.m_name, *format_ptr, b); });
        check(output.str().empty() && y.m_name == original);
        // The semantic descriptor still resolves the same name in the other
        // asset context, even if its positional index differs.
        std::stringstream encoded;
        type.write(encoded, &x.m_name, *format_ptr, a);
        NameRef decoded;
        type.read(encoded, &decoded, *format_ptr, b);
        check(decoded == original && decoded.owner() == b_ptr);
    }
    original = {};
    check(*static_cast<const std::string*>(type.dereference(&x.m_name)) == "a");
    check(*static_cast<const std::string*>(type.dereference(&y.m_name)) == "b");
    rejects([&] {
        std::ostringstream out;
        write_object(out, x, f, b);
    });
    editor::CSession edit;
    edit.select(y);
    edit.chooseListItem("m_name", 0);
    check(*static_cast<const std::string*>(type.dereference(&y.m_name)) == "other");
    check(edit.undo() && y.m_name.value() == 1);
    std::weak_ptr<NamedList> weak = a_ptr;
    a.knowledge().m_pAssetContext.reset();
    a_ptr.reset();
    check(!weak.expired() && *static_cast<const std::string*>(type.dereference(&x.m_name)) == "a");
    x.m_name = {};
    check(weak.expired());
}
void check_contexts() {
    auto& native = native_catalog();
    native.append({"native", "native"}, [] { return std::make_unique<int>(-1); });
    auto a_ptr = make_catalog(10, false), b_ptr = make_catalog(20, true);
    check(std::none_of(list_registry().begin(), list_registry().end(), [&](auto* list_ptr) {
        return list_ptr == a_ptr.get() || list_ptr == b_ptr.get();
    }));
    CContext a, b;
    a.knowledge().m_pAssetContext = std::make_shared<CAssetContext>();
    b.knowledge().m_pAssetContext = std::make_shared<CAssetContext>();
    a.knowledge().m_pAssetContext->bindCatalog(a_ptr);
    b.knowledge().m_pAssetContext->bindCatalog(b_ptr);
    rejects([&] { a.knowledge().m_pAssetContext->bindCatalog(b_ptr); });
    const auto& text = format<CText>();
    auto load = [&](CAsset& asset, const CContext& c) {
        std::istringstream source(R"({"Item"="first";"Required"="first";})");
        read_object(source, asset, text, c);
    };
    CAsset first, second;
    load(first, a);
    load(second, b);
    check(first.m_item.index() == 0 && second.m_item.index() == 1);
    check(*first.m_item == 10 && *second.m_item == 20 && *second.m_required == 20);
    check(native.count(0) == 0 && a_ptr->count(0) == 2 && b_ptr->count(1) == 2);
    Ref copy(second.m_item);
    check(b_ptr->count(1) == 3);
    editor::CSession edit;
    edit.select(second);
    auto choices = edit.listChoices("m_item");
    check(choices.size() == 2 && std::any_of(choices.begin(), choices.end(), [](const auto& item) {
              return item.first == 0 && item.second.m_human == "second";
          }));
    edit.chooseListItem("m_item", 0);
    check(*second.m_item == 21);
    check(edit.undo() && *second.m_item == 20);
    check(edit.redo() && *second.m_item == 21);
    edit.clearHistory();
    scripting::CSession script;
    auto first_token = script.bind(first), second_token = script.bind(second);
    auto first_value = script.get(first_token, "m_item");
    auto second_value = script.get(second_token, "m_item");
    check(std::get<scripting::CListToken>(first_value).m_pList == a_ptr.get());
    check(std::get<scripting::CListToken>(second_value).m_pList == b_ptr.get());
    rejects([&] { script.set(second_token, "m_item", first_value); });
    script.set(second_token, "m_item", scripting::CListToken{b_ptr.get(), 1});
    check(*second.m_item == 20);
    script.set(second_token, "m_item", second_value);
    check(*second.m_item == 21);
    auto binary = default_binary_format().encodeObject(first, a);
    CAsset binary_asset;
    std::istringstream binary_input(binary);
    default_binary_format().readObject(binary_input, binary.size(), binary_asset, b);
    check(*binary_asset.m_item == 20 && binary_asset.m_item.index() == 1);
    std::ostringstream output;
    write_tree(output, first, text, a);
    rejects([&] {
        std::ostringstream bad;
        write_tree(bad, first, text, b);
    });
    auto frozen_ptr = a.knowledge().m_pAssetContext->freeze();
    rejects([&] { frozen_ptr->bindCatalog(b_ptr); });
    std::istringstream input(output.str());
    CContext frozen;
    frozen.knowledge().m_pAssetContext = frozen_ptr;
    auto restored_ptr = read_tree(input, text, frozen);
    check(*dynamic_cast<CAsset&>(*restored_ptr).m_item == 10);
    // The document factory must construct nonnullable members against the
    // contextual catalog, not the process-wide default list.
    check(native.count(0) == 0);
    std::weak_ptr<Catalog> weak = b_ptr;
    auto borrow = copy.borrow();
    b.knowledge().m_pAssetContext.reset();
    b_ptr.reset();
    check(!weak.expired() && *borrow == 20 && *copy == 20 && *second.m_item == 21);
    // Failed assignment must leave the original catalog and count untouched.
    std::istringstream malformed(R"({"Item"="first";"Required"="missing";})");
    rejects([&] { read_object(malformed, second, text, a); });
    check(*second.m_item == 21 && *second.m_required == 20);
}
void check_selected_schema_resources() {
    initialize_self_reflection();
    // The native list was initialized by check_contexts(). The stored schema
    // describes the list identity; the payload names, not native slots or
    // contents, select entries from the reader's catalog.
    auto a_ptr = make_catalog(100, false), b_ptr = make_catalog(200, true);
    CContext a, b;
    a.knowledge().m_pAssetContext = std::make_shared<CAssetContext>();
    b.knowledge().m_pAssetContext = std::make_shared<CAssetContext>();
    a.knowledge().m_pAssetContext->bindCatalog(a_ptr);
    b.knowledge().m_pAssetContext->bindCatalog(b_ptr);
    b_ptr->appendNamed("extra", [] { return std::make_unique<int>(300); });
    CAsset source;
    std::istringstream original(R"({"Item"="first";"Required"="first";})");
    read_object(original, source, format<CText>(), a);
    const schema::CSchemaRegistry codecs;
    const auto envelope = CTextRuntimeSchemaEnvelope::withSelectedSchema();
    std::ostringstream out;
    envelope.writeTree(out, source, codecs, a);
    const auto bytes = out.str();
    std::istringstream inspect(bytes);
    check(envelope.readSchema(inspect).m_classes.empty());
    const auto layouts = envelope.readClassLayouts(inspect);
    check(layouts.size() == 2 && layouts.back().m_properties.size() == 2);
    const auto& fields = layouts.back().m_properties;
    check(fields[0].m_type.m_tag == "resource-name" &&
          fields[0].m_type.m_settings == memory::Vector<std::string>{"items", "nullable"} &&
          fields[1].m_type.m_settings == memory::Vector<std::string>{"items", "nonnull"});
    check(!a_ptr->resident(0) && !a_ptr->resident(1));
    std::istringstream input(bytes + "next");
    auto restored_ptr = envelope.readTree(input, codecs, {}, b);
    const auto& restored = dynamic_cast<const CAsset&>(*restored_ptr);
    check(restored.m_item.index() == 1 && restored.m_required.index() == 1 && input.peek() == 'n' &&
          !b_ptr->resident(1));
    std::ostringstream repeat;
    envelope.writeTree(repeat, restored, codecs, b);
    check(repeat.str() == bytes && !b_ptr->resident(1));
    check(*restored.m_item == 200 && *source.m_item == 100);
    // An absent name must still fail; content changes do not bypass identity.
    auto missing_ptr = std::make_shared<Catalog>(CName{"items", "Items"}, Catalog::Edges{},
                                                 CAsciibetical{}, ListRegistration::CONTEXT_LOCAL);
    missing_ptr->appendNamed("second", [] { return std::make_unique<int>(400); });
    CContext missing;
    missing.knowledge().m_pAssetContext = std::make_shared<CAssetContext>();
    missing.knowledge().m_pAssetContext->bindCatalog(missing_ptr);
    std::istringstream absent(bytes);
    rejects([&] { (void)envelope.readTree(absent, codecs, {}, missing); });
    check(missing_ptr->count(0) == 0 && !missing_ptr->resident(0));
    // Direct reads preserve the previous destination on failure.
    CAsset destination;
    std::istringstream previous(R"({"Item"="second";"Required"="second";})");
    read_object(previous, destination, format<CText>(), missing);
    std::ostringstream direct;
    envelope.writeObject(direct, source, codecs, a);
    std::istringstream bad(direct.str());
    rejects([&] { envelope.readObject(bad, destination, codecs, {}, missing); });
    check(destination.m_item.index() == 0 && destination.m_required.index() == 0 &&
          missing_ptr->count(0) == 2 && !missing_ptr->resident(0));
}
} // namespace
int run() try {
    check_catalog_binding_types();
    check_contexts();
    check_named_lists();
    check_selected_schema_resources();
    std::cout << "asset catalogs PASS\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
} // namespace lo6rs_test_asset_catalogs

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_asset_catalogs::run();
}
#endif
