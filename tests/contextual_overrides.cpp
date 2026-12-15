#include <lo6rs/lo6rs.hpp>
#include <lo6rs/configured_stream.hpp>
#include <iostream>
#include <sstream>

namespace lo6rs_test_contextual_overrides {

using namespace lo6rs;
using namespace lo6rs::serialization;

namespace {
void check(bool condition_bool, const char* message_ptr) {
    if (!condition_bool)
        throw std::runtime_error(message_ptr);
}
template <class F> void rejects(F&& action) {
    try {
        action();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error("expected rejection");
}
struct CShape : CObject {
    CPoint2<int> m_position{1, 2};
    int m_weight = 5;
    CShape* m_pLink = nullptr;
    LO6RS_DECLARE_CLASS(CShape, CObject);
};
LO6RS_BEGIN_CLASS(CShape, "Shape")
LO6RS_PROPERTY_NAMED(m_position, "position", "Position", point_type(integer_type<int>(0, 10)));
LO6RS_PROPERTY_NAMED(m_weight, "weight", "Weight", integer_type<int>(0, 10));
LO6RS_PROPERTY_NAMED(m_pLink, "link", "Link", object_pointer_type<CShape>());
LO6RS_END_CLASS()

void load(CShape& object, std::string_view position, const CContext& options) {
    std::istringstream in("{\"Position\"=" + std::string(position) +
                          ";\"Weight\"=5;\"Link\"=\"\";}");
    read_object(in, object, format<CText>(), options);
}
std::string save(const CShape& object, const CContext& options) {
    std::ostringstream out;
    write_object(out, object, format<CText>(), options);
    return out.str();
}
std::string encoded(const TypePtr& type_ptr, const memory::any& value) {
    std::ostringstream out;
    type_ptr->writeValue(out, value, format<CText>(), {});
    return out.str();
}
class CInvalidVariantDescriptor final : public CNativeTypeBase<int> {
public:
    TypeKind kind() const noexcept override {
        return TypeKind::VARIANT;
    }
};
class CInvalidMapDescriptor final : public CNativeTypeBase<int> {
public:
    TypeKind kind() const noexcept override {
        return TypeKind::ASSOCIATIVE;
    }
};
void compound_overrides() {
    const auto& cls = CShape::GetStaticClassInfo();
    CContext learning, independent, strict;
    learning.knowledge().m_pAssetContext =
        memory::make_shared<CAssetContext>(CompatibilityMode::PERMISSIVE);
    independent.knowledge().m_pAssetContext =
        memory::make_shared<CAssetContext>(CompatibilityMode::PERMISSIVE);
    strict.knowledge().m_pAssetContext = memory::make_shared<CAssetContext>();
    auto wide_ptr = point_type(integer_type<int>(-100, 100));
    auto choice_ptr = variant_type(string_type(), integer_type<int>(100, 200));
    auto& context = *learning.knowledge().m_pAssetContext;
    context.allowPropertyOverride(cls, "position", wide_ptr);
    context.allowPropertyOverride(cls, "position", choice_ptr);
    rejects([&] { context.allowPropertyOverride(cls, "position", wide_ptr); });
    rejects([&] { context.allowPropertyOverride(cls, "missing", wide_ptr); });
    rejects([&] { context.allowPropertyOverride(cls, "position", {}); });
    rejects([&] { context.allowPropertyOverride(cls, "position", object_pointer_type<CShape>()); });
    rejects([&] {
        context.allowPropertyOverride(cls, "position",
                                      variant_type(string_type(), object_pointer_type<CShape>()));
    });
    rejects([&] { context.allowPropertyOverride(cls, "link", wide_ptr); });
    rejects([&] {
        context.allowPropertyOverride(cls, "position", make_type<CInvalidVariantDescriptor>());
    });
    rejects([&] {
        context.allowPropertyOverride(cls, "position", make_type<CInvalidMapDescriptor>());
    });
    rejects([&] {
        strict.knowledge().m_pAssetContext->allowPropertyOverride(cls, "position", wide_ptr);
    });
    CShape previous, object;
    auto original = encoded(wide_ptr, CPoint2<int>{3, 4});
    auto expanded = encoded(wide_ptr, CPoint2<int>{30, -40});
    load(previous, original, learning);
    rejects([&] { load(object, expanded, independent); });
    rejects([&] { load(object, expanded, strict); });
    load(object, expanded, learning);
    auto effective = reflected_property(CObjectView(object), "position");
    check(effective.overridden() && effective.type().equals(*wide_ptr),
          "compound override descriptor lost");
    check(memory::any_cast<CPoint2<int>>(effective.boxed()) == CPoint2<int>{30, -40},
          "compound override lost");
    check(object.m_position == CPoint2<int>{1, 2}, "native fallback modified");
    check(previous.m_position == CPoint2<int>{3, 4} &&
              !reflected_property(CObjectView(previous), "position").overridden(),
          "previous instance invalidated");
    auto frozen_ptr = context.freeze();
    CContext frozen;
    frozen.knowledge().m_pAssetContext = frozen_ptr;
    rejects([&] { frozen_ptr->allowPropertyOverride(cls, "position", string_type()); });
    load(object, expanded, frozen);
    const auto variant =
        encoded(choice_ptr, choice_ptr->composeAlternative(0, std::string("alternate")));
    rejects([&] { load(object, variant, frozen); });
    auto observations = context.observations().size();
    rejects([&] { load(object, "[999;999;]", learning); });
    check(context.observations().size() == observations, "failed read published observations");
    check(memory::any_cast<CPoint2<int>>(
              reflected_property(CObjectView(object), "position").boxed()) == CPoint2<int>{30, -40},
          "failed read lost override");
    editor::CSession editor;
    editor.select(object);
    editor.edit("position", CPoint2<int>{40, -50});
    check(memory::any_cast<CPoint2<int>>(
              reflected_property(CObjectView(object), "position").boxed()) == CPoint2<int>{40, -50},
          "editor did not edit effective compound value");
    check(editor.undo() && editor.redo(), "compound edit history failed");
    CShape restored;
    std::istringstream input(save(object, learning));
    read_object(input, restored, format<CText>(), learning);
    check(memory::any_cast<CPoint2<int>>(
              reflected_property(CObjectView(restored), "position").boxed()) ==
              CPoint2<int>{40, -50},
          "compound round trip lost data");
    load(object, variant, learning);
    auto view = reflected_property(CObjectView(object), "position");
    check(view.type().kind() == TypeKind::VARIANT &&
              memory::any_cast<std::string>(view.type().alternativeValue(view.boxed())) ==
                  "alternate",
          "variant override lost");
    load(object, original, learning);
    check(object.m_position == CPoint2<int>{3, 4} &&
              !reflected_property(CObjectView(object), "position").overridden(),
          "native storage not restored");
}
void transactional_registration() {
    const auto& cls = CShape::GetStaticClassInfo();
    const auto& property = cls.property("position");
    CContext options;
    options.knowledge().m_pAssetContext = memory::make_shared<CAssetContext>(
        CompatibilityMode::STRICT, CompatibilityMode::PERMISSIVE);
    const auto wide_ptr = point_type(integer_type<int>(-100, 100));
    auto& context = *options.knowledge().m_pAssetContext;
    options.policy().m_prepareAssetRead = [&](const CContext& active) {
        active.transitionCompatibility(CompatibilityMode::PERMISSIVE);
        active.allowPropertyOverride(cls, "position", wide_ptr);
    };
    CShape object;
    rejects([&] { load(object, "[999;999;]", options); });
    check(context.mode() == CompatibilityMode::STRICT && context.observations().empty(),
          "failed registration transaction changed context");
    const auto value = encoded(wide_ptr, CPoint2<int>{30, -40});
    load(object, value, options);
    check(context.mode() == CompatibilityMode::PERMISSIVE &&
              options.propertyOverrideTypes(cls, property).size() == 1,
          "registration was not committed exactly once");
    options.policy().m_prepareAssetRead = {};
    load(object, value, options);
    CContext limited = options;
    limited.limits().m_maxCollection = 0;
    rejects([&] { load(object, value, limited); });
    check(memory::any_cast<CPoint2<int>>(
              reflected_property(CObjectView(object), "position").boxed()) == CPoint2<int>{30, -40},
          "collection limit changed effective value");
}
void binary_overrides() {
    const auto& cls = CShape::GetStaticClassInfo();
    auto wide_ptr = point_type(integer_type<int>(-100, 100));
    using Choice = std::variant<std::string, int>;
    auto choice_ptr = variant_type(string_type(), integer_type<int>(100, 200));
    CContext wide_source, variant_source, learning, independent;
    wide_source.knowledge().m_pAssetContext =
        memory::make_shared<CAssetContext>(CompatibilityMode::TRANSLATED);
    variant_source.knowledge().m_pAssetContext =
        memory::make_shared<CAssetContext>(CompatibilityMode::TRANSLATED);
    learning.knowledge().m_pAssetContext =
        memory::make_shared<CAssetContext>(CompatibilityMode::PERMISSIVE);
    independent.knowledge().m_pAssetContext =
        memory::make_shared<CAssetContext>(CompatibilityMode::PERMISSIVE);
    wide_source.knowledge().m_pAssetContext->select(
        cls, CCompatibilityProfile{
                 CName{"wide", "Wide"},
                 {CSerializedField::adapt<CShape, CPoint2<int>>(
                      "Position", wide_ptr, [](const CShape&) { return CPoint2<int>{30, -40}; },
                      [](CShape&, CPoint2<int>) {}),
                  {"weight", "Weight"},
                  {"link", "Link"}},
                 {}});
    variant_source.knowledge().m_pAssetContext->select(
        cls, CCompatibilityProfile{
                 CName{"choice", "Choice"},
                 {CSerializedField::adapt<CShape, Choice>(
                      "Position", choice_ptr,
                      [](const CShape&) { return Choice(std::in_place_index<0>, "alternate"); },
                      [](CShape&, Choice) {}),
                  {"weight", "Weight"},
                  {"link", "Link"}},
                 {}});
    auto& context = *learning.knowledge().m_pAssetContext;
    // Multiple semantic alternatives may have identical physical layouts.
    context.allowPropertyOverride(cls, "position", point_type(integer_type<int>(-20, 20)));
    context.allowPropertyOverride(cls, "position", wide_ptr);
    context.allowPropertyOverride(cls, "position", choice_ptr);
    const auto& binary = default_binary_format();
    CShape object;
    const auto wide = binary.encodeObject(object, wide_source);
    const auto choice = binary.encodeObject(object, variant_source);
    auto load_binary = [&](std::string_view bytes, const CContext& options) {
        std::istringstream in{std::string(bytes)};
        binary.readObject(in, bytes.size(), object, options);
    };
    rejects([&] { load_binary(wide, independent); });
    rejects([&] { load_binary(choice, independent); });
    load_binary(wide, learning);
    auto view = reflected_property(CObjectView(object), "position");
    check(view.overridden() && view.type().equals(*wide_ptr),
          "Binary selected incorrect candidate");
    check(memory::any_cast<CPoint2<int>>(view.boxed()) == CPoint2<int>{30, -40},
          "Binary point lost");
    check(binary.encodeObject(object, learning) == wide, "Binary point round trip changed bytes");
    CContext frozen;
    frozen.knowledge().m_pAssetContext = context.freeze();
    load_binary(wide, frozen);
    rejects([&] { load_binary(choice, frozen); });
    load_binary(choice, learning);
    view = reflected_property(CObjectView(object), "position");
    check(view.type().equals(*choice_ptr) &&
              memory::any_cast<std::string>(view.type().alternativeValue(view.boxed())) ==
                  "alternate",
          "Binary variant override lost");
    check(binary.encodeObject(object, learning) == choice,
          "Binary variant round trip changed bytes");
    editor::CSession editor;
    editor.select(object);
    editor.edit("position", choice_ptr->composeAlternative(1, 150));
    const auto edited = binary.encodeObject(object, learning);
    load_binary(edited, learning);
    view = reflected_property(CObjectView(object), "position");
    check(view.type().activeAlternative(view.boxed()) == 1 &&
              memory::any_cast<int>(view.type().alternativeValue(view.boxed())) == 150,
          "Binary variant edit lost");
    const auto count = context.observations().size();
    rejects([&] { load_binary(std::string_view(edited).substr(0, edited.size() - 1), learning); });
    check(context.observations().size() == count && object.m_position == CPoint2<int>{1, 2},
          "Binary failure changed context or fallback");
}

} // namespace

int run() try {
    compound_overrides();
    transactional_registration();
    binary_overrides();
    std::cout << "contextual overrides: pass\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
} // namespace lo6rs_test_contextual_overrides

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_contextual_overrides::run();
}
#endif
