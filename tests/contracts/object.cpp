#include "cases.hpp"
#include <lo6rs/lo6rs.hpp>
using namespace lo6rs;
using namespace lo6rs::serialization;
struct Node : CObject {
    int value = 3;
    std::string label = "original";
    std::vector<int> values{1, 2};
    Node* next = nullptr;
    std::shared_ptr<Node> child;
    std::weak_ptr<Node> weak;
    int add(int n) {
        value += n;
        return value;
    }
    LO6RS_DECLARE_CLASS(Node, CObject);
};
struct Derived : Node {
    int extra = 7;
    LO6RS_DECLARE_CLASS(Derived, Node);
};
struct Other : CObject {
    LO6RS_DECLARE_CLASS(Other, CObject);
};
LO6RS_DEFINE_UNKNOWN_OBJECT(Node, UnknownNode, "Unknown Contract Node")
LO6RS_BEGIN_CLASS(Node, "Contract Node")
LO6RS_PROPERTY(value, "Value", integer_type<int>(0, 10));
LO6RS_PROPERTY(label, "Label", string_type());
LO6RS_PROPERTY(values, "Values", sequence_type<int>(integer_type<int>(0, 10)));
LO6RS_PROPERTY(next, "Next", object_pointer_type<Node>());
LO6RS_PROPERTY(child, "Child", shared_object_type<Node>());
LO6RS_PROPERTY(weak, "Weak", weak_object_type<Node>());
LO6RS_METHOD(add, "Add", integer_type<int>(), integer_type<int>(0, 5));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(Derived, "Contract Derived") LO6RS_PROPERTY(extra, "Extra", integer_type<int>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(Other, "Contract Other")
LO6RS_END_CLASS() template <class F> std::string save(const CObject& o, const CContext& c = {}) {
    std::ostringstream out;
    write_object(out, o, format<F>(), c);
    return out.str();
}
template <class F> void load(std::string bytes, CObject& o, const CContext& c = {}) {
    std::istringstream in(bytes);
    read_object(in, o, format<F>(), c);
}
template <class F> CObjectGraph graph(const CObject& n, const CContext& c = {}) {
    std::stringstream s;
    write_graph(s, n, format<F>(), c);
    return read_graph(s, format<F>(), c);
}
FORMAT_CASE(truncated_object_does_not_commit_early_fields) {
    Node a, b;
    a.value = 8;
    a.label = "changed";
    auto bytes = save<F>(a);
    while (!bytes.empty() && (bytes.back() == '\n' || bytes.back() == '\r'))
        bytes.pop_back();
    bytes.pop_back();
    REJECTS(load<F>(bytes, b));
    CHECK(b.value == 3 && b.label == "original" && b.values == std::vector<int>({1, 2}));
}
FORMAT_CASE(invalid_native_member_rejected_on_write) {
    Node a;
    a.values = {1, 11};
    REJECTS(save<F>(a));
}
FORMAT_CASE(independent_objects_with_equal_values_remain_distinct) {
    auto a = std::make_shared<Node>(), b = std::make_shared<Node>(), c = std::make_shared<Node>();
    a->child = b;
    a->next = c.get();
    auto g = graph<F>(*a);
    auto& r = dynamic_cast<Node&>(g.root());
    CHECK(g.size() == 3 && r.child && r.next && r.child.get() != r.next &&
          r.child->value == r.next->value);
}
FORMAT_CASE(raw_and_shared_aliases_preserve_identity) {
    Node a;
    auto b = std::make_shared<Derived>();
    a.child = b;
    a.next = b.get();
    auto g = graph<F>(a);
    auto& r = dynamic_cast<Node&>(g.root());
    CHECK(g.size() == 2 && r.child.get() == r.next && dynamic_cast<Derived*>(r.next));
}
FORMAT_CASE(self_reference_resolves_to_root) {
    Node a;
    a.next = &a;
    auto g = graph<F>(a);
    auto& r = dynamic_cast<Node&>(g.root());
    CHECK(g.size() == 1 && r.next == &r);
}
FORMAT_CASE(expired_weak_reference_remains_expired) {
    Node a;
    {
        auto b = std::make_shared<Node>();
        a.weak = b;
    }
    auto g = graph<F>(a);
    CHECK(g.size() == 1 && dynamic_cast<Node&>(g.root()).weak.expired());
}
FORMAT_CASE(shared_control_block_survives_graph_release) {
    Node a;
    a.child = std::make_shared<Derived>();
    a.child->value = 9;
    std::shared_ptr<Node> child;
    {
        auto g = graph<F>(a);
        child = dynamic_cast<Node&>(g.root()).child;
    }
    CHECK(child && child->value == 9 && dynamic_cast<Derived*>(child.get()));
}
FORMAT_CASE(address_identity_preserves_mixed_ownership) {
    Node a;
    a.child = std::make_shared<Node>();
    a.next = a.child.get();
    a.weak = a.child;
    CContext c;
    c.object_identity = ObjectIdentityEncoding::ADDRESS32;
    auto g = graph<F>(a, c);
    auto& r = dynamic_cast<Node&>(g.root());
    CHECK(r.child && r.child.get() == r.next && r.weak.lock() == r.child && g.size() == 2);
}
FORMAT_CASE(external_reference_wrong_class_rejected_without_mutation) {
    Node a, b, target;
    a.next = &target;
    a.value = 9;
    CContext w;
    w.bind("target", target);
    Other other;
    CContext r;
    r.bind("target", other);
    REJECTS(load<F>(save<F>(a, w), b, r));
    CHECK(b.value == 3 && b.next == nullptr);
}
FORMAT_CASE(external_reference_missing_rejected_without_mutation) {
    Node a, b, target;
    a.next = &target;
    a.value = 9;
    CContext w;
    w.bind("target", target);
    REJECTS(load<F>(save<F>(a, w), b));
    CHECK(b.value == 3 && b.next == nullptr);
}
FORMAT_CASE(sequential_stream_preserves_record_boundary) {
    Node a, b, c, d;
    a.value = 2;
    b.value = 9;
    std::stringstream s;
    write_object(s, a, format<F>());
    write_object(s, b, format<F>());
    read_object(s, c, format<F>());
    read_object(s, d, format<F>());
    CHECK(c.value == 2 && d.value == 9);
}
CASE(duplicate_external_identity_rejected) {
    Node a, b;
    CContext c;
    c.bind("one", a);
    REJECTS_AS(CError, c.bind("one", b));
    REJECTS_AS(CError, c.bind("two", a));
    CHECK(c.objects.at("one") == &a);
}
CASE(duplicate_identity_across_const_and_mutable_rejected) {
    Node a, b;
    CContext c;
    c.bind("one", std::as_const(a));
    REJECTS_AS(CError, c.bind("one", b));
    CHECK(c.const_objects.at("one") == &a);
}
CASE(reflected_type_checks_do_not_mutate_native_object) {
    Node a;
    auto& p = a.classInfo().property("value");
    REJECTS(p.set(a, 11));
    REJECTS(p.set(a, 1.5));
    CHECK(a.value == 3);
}
CASE(inherited_property_applies_to_derived_instance) {
    Derived a;
    Node::staticClassInfo().property("value").set(a, 10);
    CHECK(a.value == 10 && a.extra == 7);
}
CASE(reflected_method_rejects_const_receiver) {
    Node a;
    REJECTS(a.classInfo().method("add").invoke(std::as_const(a), {1}));
    CHECK(a.value == 3);
}
CASE(reflected_method_rejects_invalid_arguments_before_call) {
    Node a;
    auto& method = a.classInfo().method("add");
    REJECTS(method.invoke(a, {6}));
    REJECTS(method.invoke(a, {1, 2}));
    CHECK(a.value == 3);
}
CASE(editor_invalid_edit_does_not_discard_redo) {
    Node a;
    editor::CSession e;
    e.select(a);
    e.edit("value", 7);
    CHECK(e.undo());
    REJECTS(e.edit("value", 11));
    CHECK(a.value == 3 && e.redo() && a.value == 7);
}
CASE(editor_new_edit_replaces_redo_branch) {
    Node a;
    editor::CSession e;
    e.select(a);
    e.edit("value", 7);
    CHECK(e.undo());
    e.edit("label", std::string("new"));
    CHECK(!e.redo() && a.value == 3 && a.label == "new");
}
CASE(editor_text_trailing_input_rejected) {
    Node a;
    editor::CSession e;
    e.select(a);
    REJECTS(e.edit_text("value", "5 6"));
    CHECK(a.value == 3 && !e.undo());
}
CASE(editor_failed_nested_edit_is_atomic) {
    Node a;
    editor::CSession e;
    e.select(a);
    REJECTS(e.edit_path("values", {1}, 11));
    CHECK(a.values == std::vector<int>({1, 2}) && !e.undo());
}
CASE(editor_insert_at_end_and_undo) {
    Node a;
    editor::CSession e;
    e.select(a);
    e.insert_element("values", 2, 9);
    CHECK(a.values == std::vector<int>({1, 2, 9}));
    CHECK(e.undo() && a.values == std::vector<int>({1, 2}));
}
CASE(editor_invalid_erase_keeps_history) {
    Node a;
    editor::CSession e;
    e.select(a);
    e.edit("value", 4);
    REJECTS(e.erase_element("values", 2));
    CHECK(e.undo() && a.value == 3 && a.values == std::vector<int>({1, 2}));
}
CASE(editor_readonly_cannot_add_generic_field) {
    Node a;
    editor::CSession e;
    e.select(std::as_const(a));
    REJECTS(e.add_generic_text("Future", "1"));
    CHECK(a.genericProperties().empty());
}
CASE(editor_group_failure_releases_new_shared_owner) {
    Node a;
    auto b = std::make_shared<Node>();
    std::weak_ptr<Node> weak = b;
    editor::CSession e;
    e.select(a);
    REJECTS(e.transaction([&](auto& s) {
        s.edit("child", b);
        s.edit("value", 11);
    }));
    b.reset();
    CHECK(!a.child && weak.expired() && !e.undo());
}
CASE(editor_duplicate_independent_value_collection) {
    Node a;
    editor::CSession e;
    e.select(a);
    auto& b = dynamic_cast<Node&>(e.duplicate("copy"));
    e.edit_path("values", {0}, 9);
    CHECK(b.values[0] == 9 && a.values[0] == 1);
}
CASE(editor_expired_selection_reports_failure) {
    editor::CSession e;
    auto a = std::make_unique<Node>();
    e.select(*a);
    a.reset();
    REJECTS(e.inspect());
    REJECTS(e.edit("value", 4));
}
CASE(named_fields_can_be_reordered) {
    Node a;
    load<CText>(R"({"Weak"="";"Child"="";"Next"="";"Values"=[];"Label"="reordered";"Value"=9;})", a);
    CHECK(a.value == 9 && a.label == "reordered" && a.values.empty());
}
CASE(unknown_property_with_known_programmatic_name_rejected) {
    Node a;
    CContext c;
    c.unknown_fields = UnknownFieldPolicy::PRESERVE;
    auto bytes = save<CText>(a);
    bytes.insert(bytes.find('}'), "\"value\" = 9;\n");
    REJECTS(load<CText>(bytes, a, c));
    CHECK(a.genericProperties().empty() && a.value == 3);
}
int main(int argc, char** argv) {
    return contracts::run(argc, argv);
}
