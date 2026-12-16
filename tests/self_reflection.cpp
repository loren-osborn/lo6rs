#include <lo6rs/lo6rs.hpp>
#include <lo6rs/self_reflection.hpp>
#include <lo6rs/schema_definitions.hpp>
#include <iostream>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool condition_bool, const char* message_ptr) {
    if (!condition_bool)
        throw std::runtime_error(message_ptr);
}
template <class F> void rejects(F action) {
    try {
        action();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error("expected rejection");
}
struct CExample : CObject {
    int m_score = 3;
    int addScore(int value) const {
        return m_score + value;
    }
    int addNative(int value) const {
        return m_score + value;
    }
    LO6RS_DECLARE_CLASS(CExample, CObject);
};
LO6RS_BEGIN_CLASS(CExample, "Example")
LO6RS_PROPERTY_NAMED(m_score, "score", "Score", integer_type<int>(1, 10));
LO6RS_METHOD(addScore, "Add Score", integer_type<int>(),
             parameter("value", integer_type<int>(1, 10), 2));
LO6RS_NATIVE_METHOD(addNative, "Add Native", native_parameter<int>("value", 4));
LO6RS_END_CLASS()

void live_descriptors() {
    static_assert(std::derived_from<CClassInfo, CObject>);
    static_assert(std::derived_from<CProperty, CObject>);
    static_assert(std::derived_from<CType, CObject>);
    static_assert(std::derived_from<CMethod, CObject>);
    static_assert(std::derived_from<CParameter, CObject>);
    const auto before = class_registry().size();
    check(CType::GetStaticClassInfo().isPublished() &&
              CProperty::GetStaticClassInfo().isPublished() &&
              CClassInfo::GetStaticClassInfo().isPublished() &&
              CMethod::GetStaticClassInfo().isPublished() &&
              CParameter::GetStaticClassInfo().isPublished() &&
              CIntegerType<int>::GetStaticClassInfo().isPublished(),
          "standard metaclasses not published at startup");
    check(class_registry().size() == before, "metaclass lookup changed startup registry");
    const auto& cls = CExample::GetStaticClassInfo();
    const auto& meta = CClassInfo::GetStaticClassInfo();
    const auto& prop = cls.property("score");
    const auto& type = prop.type();
    for (const CObject* descriptor_ptr :
         {static_cast<const CObject*>(&cls), static_cast<const CObject*>(&prop),
          static_cast<const CObject*>(&type)}) {
        const auto& descriptor = *descriptor_ptr;
        check(memory::any_cast<bool>(
                  descriptor.GetClassInfo().method("definitionReadOnly").invoke(descriptor, {})),
              "authoritative descriptor lacks explicit read-only marker");
    }
    check(!prop.readOnly(), "descriptor immutability made instance property read-only");
    CExample instance;
    reflected_property(CObjectView(instance), "score").assign(7);
    check(instance.m_score == 7, "native instance became read-only");
    schema::CSchemaClass portable;
    reflected_property(CObjectView(portable), "programmatic").assign(std::string("Historical"));
    check(!CObjectView(portable).readOnly() && portable.m_programmatic == "Historical",
          "portable schema declaration became immutable");
    rejects([&] { const_cast<CClassInfo&>(cls).setDynamicProperties({}); });
    rejects([&] { const_cast<CProperty&>(prop).setDynamicProperties({}); });
    check(&cls.GetClassInfo() == &meta && &meta.GetClassInfo() == &meta,
          "metaclass bootstrap identity");
    check(&prop.GetClassInfo() == &CProperty::GetStaticClassInfo(), "property metaclass identity");
    check(type.GetClassInfo().isA(CType::GetStaticClassInfo()) &&
              &type.GetClassInfo() == &CIntegerType<int>::GetStaticClassInfo(),
          "type metaclass identity");
    check(!type.GetClassInfo().isA(CFloatType<double>::GetStaticClassInfo()),
          "unsafe concrete cast authorized");
    check(descriptor_cast<CIntegerType<int>>(&type) == &type &&
              !descriptor_cast<CFloatType<double>>(&type) &&
              !descriptor_cast<CIntegerType<int>>(nullptr),
          "checked descriptor downcast failed");
    const auto& concrete = static_cast<const CIntegerType<int>&>(type);
    check(concrete.minimum() == 1 && concrete.maximum() == 10,
          "checked static cast lost constraints");
    auto minimum = type.GetClassInfo().method("minimum").invoke(type, {});
    check(memory::any_cast<int>(minimum) == 1, "precise minimum lost");
    auto wide_ptr = integer_type<std::uint64_t>(1, UINT64_MAX, UINT64_MAX);
    check(memory::any_cast<std::uint64_t>(
              wide_ptr->GetClassInfo().method("maximum").invoke(*wide_ptr, {})) == UINT64_MAX,
          "wide numeric constraint lost precision");
    check(memory::any_cast<std::uint64_t>(
              wide_ptr->GetClassInfo().method("initialValue").invoke(*wide_ptr, {})) == UINT64_MAX,
          "wide numeric default lost precision");
    check(memory::any_cast<memory::String>(
              reflected_property(CObjectView(cls), "programmatic").boxed()) == "CExample",
          "class name not live");
    check(memory::any_cast<const CClassInfo*>(
              reflected_property(CObjectView(cls), "parent").boxed()) == cls.parent(),
          "parent identity lost");
    auto props =
        memory::any_cast<std::vector<const CProperty*>>(meta.method("properties").invoke(cls, {}));
    check(props.size() == 1 && props[0] == &prop, "property identity lost");
    check(memory::any_cast<TypePtr>(reflected_property(CObjectView(prop), "type").boxed()).get() ==
              &type,
          "type identity lost");
    auto kind = type.GetClassInfo().method("kind").invoke(type, {});
    check(memory::any_cast<TypeKind>(kind) == TypeKind::INTEGER, "semantic kind lost");
    auto size = type.GetClassInfo().method("size").invoke(type, {});
    check(memory::any_cast<std::size_t>(size) == sizeof(int), "native size lost");
    editor::CSession editor;
    editor.select(const_cast<CProperty&>(prop));
    check(editor.readOnly() && !editor.editable("type"), "editor exposed writable metadata");
    editor.follow("type");
    check(&editor.inspect() == &type && editor.readOnly(),
          "editor did not navigate to actual type");
    check(editor.back() && &editor.inspect() == &prop, "metadata editor back navigation");
    scripting::CSession scripting;
    auto cls_token = scripting.bind(const_cast<CClassInfo&>(cls));
    check(std::get<std::string>(scripting.get(cls_token, "programmatic")) == "CExample",
          "script class name lost");
    rejects([&] { scripting.set(cls_token, "programmatic", std::string("replacement")); });
    // The existing script security boundary requires explicit exposure of
    // every returned object; self-reflection must not bypass that rule.
    rejects([&] { scripting.invoke(cls_token, "properties", {}); });
    scripting.bind(prop);
    scripting.bind(type);
    auto props_value = scripting.invoke(cls_token, "properties", {});
    auto property_token =
        std::get<scripting::CObjectToken>(std::get<scripting::Array>(props_value).at(0));
    auto type_token = std::get<scripting::CObjectToken>(scripting.get(property_token, "type"));
    check(std::get<std::string>(scripting.invoke(type_token, "kind", {})) == "INTEGER",
          "script type traversal failed");
    const auto count = class_registry().size();
    initialize_self_reflection();
    check(class_registry().size() == count, "duplicate metaclass registration");
    for (const auto* cls_ptr :
         {&meta, &CProperty::GetStaticClassInfo(), &CType::GetStaticClassInfo()}) {
        check(cls_ptr->inspectionOnly() && !cls_ptr->constructible(),
              "metaclass permits object construction");
        rejects([&] { cls_ptr->create(); });
    }
    // Direct descriptor access must not make a published native schema writable.
    auto& mutable_cls = const_cast<CClassInfo&>(cls);
    auto name = reflected_property(CObjectView(mutable_cls), "programmatic");
    check(name.readOnly(), "read-only descriptor property advertised writable");
    rejects([&] { name.assign(memory::String("replacement")); });
    rejects([&] { meta.property("programmatic").address(mutable_cls); });
    rejects([&] { meta.property("programmatic").set(mutable_cls, memory::String("replacement")); });
    rejects(
        [&] { meta.property("programmatic").restore(mutable_cls, memory::String("replacement")); });
    check(cls.name().m_programmatic == "CExample", "published schema changed");
    check(CObjectView(mutable_cls).readOnly(), "native metadata exposure granted mutable access");
    rejects([&] { CObjectView(mutable_cls).get(); });
    auto type_handle = scripting.nativeHandle(type_token);
    check(type_handle.getCompatible<const CType>() == &type && !type_handle.getCompatible<CType>(),
          "ILCPL descriptor upcast or constness failed");
    std::istringstream malicious("{}");
    rejects([&] { read_object(malicious, mutable_cls, format<CText>()); });
    check(malicious.tellg() == 0, "inspection-only read consumed bytes");
    std::ostringstream output;
    rejects([&] { write_object(output, cls, format<CText>()); });
    check(output.str().empty(), "inspection-only write emitted data");
    CExample example;
    std::stringstream serialized;
    write_tree(serialized, example, format<CText>());
    auto restored_ptr = read_tree(serialized, format<CText>());
    check(dynamic_cast<CExample&>(*restored_ptr).m_score == 3, "ordinary serialization changed");
}
void structural_descriptors() {
    auto integer_ptr = integer_type<int>(0, 20);
    auto array_ptr = array_type<int, 3>(integer_ptr);
    auto reference_ptr = object_pointer_type<const CExample>(false);
    auto enum_ptr = enum_type<unsigned>({{1, {"one", "One"}}, {2, {"two", "Two"}}});
    auto bits_ptr =
        bitfield_type<std::uint8_t>({CBitfieldField({"flag", "Flag"}, 0, 1, boolean_type())});
    const auto& meta = CType::GetStaticClassInfo();
    check(memory::any_cast<std::optional<std::size_t>>(
              meta.method("fixedExtent").invoke(*array_ptr, {})) == 3,
          "array extent lost");
    check(!memory::any_cast<std::optional<std::size_t>>(
              meta.method("fixedExtent").invoke(*integer_ptr, {})),
          "noncollection acquired an extent");
    check(memory::any_cast<const CClassInfo*>(
              meta.method("referencedClass").invoke(*reference_ptr, {})) ==
              &CExample::GetStaticClassInfo(),
          "referenced class identity lost");
    check(memory::any_cast<ObjectReferenceKind>(
              meta.method("objectReferenceKind").invoke(*reference_ptr, {})) ==
                  ObjectReferenceKind::BORROWED &&
              memory::any_cast<bool>(meta.method("pointeeConst").invoke(*reference_ptr, {})),
          "reference semantics lost");
    auto choices =
        memory::any_cast<std::vector<CName>>(meta.method("choices").invoke(*enum_ptr, {}));
    check(choices.size() == 2 && choices[1].m_programmatic == "two", "enum names lost");
    auto fields = memory::any_cast<std::span<const CBitfieldMember>>(
        meta.method("bitfieldMembers").invoke(*bits_ptr, {}));
    check(fields.size() == 1 && fields.data() == bits_ptr->bitfieldMembers().data(),
          "bitfield member identity lost");
}
void callable_descriptors() {
    const auto& cls = CExample::GetStaticClassInfo();
    const auto& method = cls.method("addScore");
    const auto& parameter = method.parameters().at(0);
    auto methods = memory::any_cast<std::vector<const CMethod*>>(
        cls.GetClassInfo().method("methods").invoke(cls, {}));
    check(std::find(methods.begin(), methods.end(), &method) != methods.end(),
          "method identity lost");
    check(&method.GetClassInfo() == &CMethod::GetStaticClassInfo() &&
              &parameter.GetClassInfo() == &CParameter::GetStaticClassInfo(),
          "callable metaclass identity");
    auto parameters = memory::any_cast<std::vector<const CParameter*>>(
        method.GetClassInfo().method("parameters").invoke(method, {}));
    check(parameters.size() == 1 && parameters.front() == &parameter, "parameter identity lost");
    check(memory::any_cast<TypePtr>(reflected_property(CObjectView(method), "returnType").boxed())
                  .get() == method.semanticReturnType(),
          "return type identity lost");
    check(memory::any_cast<TypePtr>(reflected_property(CObjectView(parameter), "type").boxed()) ==
              parameter.m_pType,
          "parameter type identity lost");
    check(memory::any_cast<memory::String>(
              reflected_property(CObjectView(parameter), "name").boxed()) == "value",
          "parameter name lost");
    check(memory::any_cast<int>(*memory::any_cast<std::optional<memory::any>>(
              parameter.GetClassInfo().method("defaultArgument").invoke(parameter, {}))) == 2,
          "parameter default lost");
    const auto& native = cls.method("addNative");
    check(
        !memory::any_cast<TypePtr>(reflected_property(CObjectView(native), "returnType").boxed()) &&
            !memory::any_cast<TypePtr>(
                reflected_property(CObjectView(native.parameters().front()), "type").boxed()),
        "native-only signature acquired a false CType");
    check(CObjectView(const_cast<CMethod&>(method)).readOnly() &&
              CObjectView(const_cast<CParameter&>(parameter)).readOnly(),
          "callable descriptor writable");
    rejects([&] {
        reflected_property(CObjectView(const_cast<CParameter&>(parameter)), "name")
            .assign(memory::String("bad"));
    });
    CExample example;
    check(memory::any_cast<int>(method.invoke(example, {})) == 5 &&
              memory::any_cast<int>(native.invoke(example, {})) == 7,
          "invocation changed");
    std::ostringstream output;
    rejects([&] { write_object(output, method, format<CText>()); });
    check(output.str().empty(), "method serialization leaked executable definition");
}
void concrete_registration() {
    using Descriptor = CSequenceType<int>;
    auto sequence_ptr = sequence_type(integer_type<int>());
    check(&sequence_ptr->GetClassInfo() == &CType::GetStaticClassInfo(),
          "unregistered type has false identity");
    rejects([&] { Descriptor::GetStaticClassInfo(); });
    check(!descriptor_cast<Descriptor>(sequence_ptr.get()),
          "unregistered descriptor cast accepted");
    const auto count = class_registry().size();
    const CName name{"lo6rs::CIntSequenceType", "Integer Sequence Type"};
    rejects([&] {
        register_type_descriptor_class<Descriptor>(name, [](CClassInfo& info) {
            check(&Descriptor::GetStaticClassInfo() == &info,
                  "provisional concrete descriptor identity unavailable");
            throw std::runtime_error("failed metaclass configuration");
        });
    });
    check(class_registry().size() == count && !descriptor_cast<Descriptor>(sequence_ptr.get()),
          "failed metaclass construction published identity");
    const auto* meta_ptr = &register_type_descriptor_class<Descriptor>(name, [](CClassInfo& info) {
        info.addMethod({"component", "Component"}, &Descriptor::capElementType,
                       object_pointer_type<const CType>());
    });
    const auto& meta = *meta_ptr;
    check(meta.staticClassAccessor() == &Descriptor::GetStaticClassInfo &&
              CClassReference(&meta).accessor() == &Descriptor::GetStaticClassInfo,
          "concrete descriptor does not retain its static accessor");
    check(&sequence_ptr->GetClassInfo() == &meta && meta.isA(CType::GetStaticClassInfo()) &&
              descriptor_cast<Descriptor>(sequence_ptr.get()) != nullptr,
          "explicit concrete metaclass registration failed");
    check(memory::any_cast<const CType*>(meta.method("component").invoke(*sequence_ptr, {})) ==
              sequence_ptr->elementType(),
          "concrete metaclass method lost child identity");
    check(&register_type_descriptor_class<Descriptor>(
              name,
              [](CClassInfo&) {
                  throw std::runtime_error("published metaclass configured twice");
              }) == &meta,
          "repeat registration changed identity");
    rejects([&] {
        register_type_descriptor_class<Descriptor>({"Other", "Other"}, [](CClassInfo&) {});
    });
    check(class_registry().size() == count + 1, "concrete registration changed unrelated registry");
}
void contextual_descriptors() {
    CContext left, right;
    left.knowledge().m_pAssetContext =
        memory::make_shared<CAssetContext>(CompatibilityMode::TRANSLATED);
    right.knowledge().m_pAssetContext =
        memory::make_shared<CAssetContext>(CompatibilityMode::TRANSLATED);
    auto define = [](CAssetContext& context, int max) -> const CClassInfo& {
        auto definition_ptr = std::make_unique<CRuntimeDefinedClass>(
            CName{"LocalExample", "Local Example"}, &CExample::GetStaticClassInfo());
        definition_ptr->addRuntimeProperty({"extra", "Extra"}, integer_type<int>(0, max));
        return context.addClass(std::move(definition_ptr), [](const CClassInfo& cls) {
            return std::make_unique<CRuntimeDefined<CExample>>(cls);
        });
    };
    const auto& a = define(*left.knowledge().m_pAssetContext, 10);
    const auto& b = define(*right.knowledge().m_pAssetContext, 20);
    check(&a != &b && &a.GetClassInfo() == &b.GetClassInfo(), "local definitions lost identity");
    const auto& prop = a.property("extra");
    const auto& other = b.property("extra");
    check(&prop != &other && prop.type().numericBounds()->m_maximum == 10 &&
              other.type().numericBounds()->m_maximum == 20,
          "local metadata mixed");
    CObjectView class_view(a), property_view(prop);
    auto object_ptr = a.create();
    left.knowledge().m_pAssetContext.reset();
    check(class_view.alive() && property_view.alive(), "object did not retain local metadata");
    object_ptr.reset();
    check(!class_view.alive() && !property_view.alive(), "metadata view outlived owner");
    rejects([&] { class_view.read(); });
    rejects([&] { property_view.read(); });
    check(b.isPublished(), "destroying one context invalidated another");
}
} // namespace
int main() try {
    live_descriptors();
    callable_descriptors();
    structural_descriptors();
    concrete_registration();
    contextual_descriptors();
    std::cout << "self reflection PASS\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
