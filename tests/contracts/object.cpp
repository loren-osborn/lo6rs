#include "cases.hpp"
#include <lo6rs/lo6rs.hpp>
using namespace lo6rs;
using namespace lo6rs::serialization;
struct CTestNode : CObject {
    int m_value = 3;
    std::string m_label = "original";
    std::vector<int> m_values{1, 2};
    CTestNode* m_pNext = nullptr;
    std::shared_ptr<CTestNode> m_pChild;
    std::weak_ptr<CTestNode> m_pWeak;
    int add(int n) {
        m_value += n;
        return m_value;
    }
    LO6RS_DECLARE_CLASS(CTestNode, CObject);
};
struct CDerived : CTestNode {
    int m_extra = 7;
    LO6RS_DECLARE_CLASS(CDerived, CTestNode);
};
struct COther : CObject {
    LO6RS_DECLARE_CLASS(COther, CObject);
};
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CTestNode, CUnknownNode, "UnknownNode", "Unknown Contract Node")
LO6RS_BEGIN_CLASS_NAMED(CTestNode, "Node", "Contract Node")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>(0, 10));
LO6RS_PROPERTY_NAMED(m_label, "label", "Label", string_type());
LO6RS_PROPERTY_NAMED(m_values, "values", "Values", sequence_type<int>(integer_type<int>(0, 10)));
LO6RS_PROPERTY_NAMED(m_pNext, "next", "Next", object_pointer_type<CTestNode>());
LO6RS_PROPERTY_NAMED(m_pChild, "child", "Child", shared_object_type<CTestNode>());
LO6RS_PROPERTY_NAMED(m_pWeak, "weak", "Weak", weak_object_type<CTestNode>());
LO6RS_METHOD(add, "Add", integer_type<int>(), integer_type<int>(0, 5));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CDerived, "Derived", "Contract Derived")
LO6RS_PROPERTY_NAMED(m_extra, "extra", "Extra", integer_type<int>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(COther, "Other", "Contract Other")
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
LO6RS_TEST_FORMAT_CASE(truncated_object_does_not_commit_early_fields,
                       CTruncatedObjectDoesNotCommitEarlyFields,
                       REGISTER_TRUNCATED_OBJECT_DOES_NOT_COMMIT_EARLY_FIELDS) {
    CTestNode a, b;
    a.m_value = 8;
    a.m_label = "changed";
    auto bytes = save<F>(a);
    while (!bytes.empty() && (bytes.back() == '\n' || bytes.back() == '\r'))
        bytes.pop_back();
    bytes.pop_back();
    LO6RS_TEST_REJECTS(load<F>(bytes, b));
    LO6RS_TEST_CHECK(b.m_value == 3 && b.m_label == "original" &&
                     b.m_values == std::vector<int>({1, 2}));
}
LO6RS_TEST_FORMAT_CASE(invalid_native_member_rejected_on_write, CInvalidNativeMemberRejectedOnWrite,
                       REGISTER_INVALID_NATIVE_MEMBER_REJECTED_ON_WRITE) {
    CTestNode a;
    a.m_values = {1, 11};
    LO6RS_TEST_REJECTS(save<F>(a));
}
LO6RS_TEST_FORMAT_CASE(independent_objects_with_equal_values_remain_distinct,
                       CIndependentObjectsWithEqualValuesRemainDistinct,
                       REGISTER_INDEPENDENT_OBJECTS_WITH_EQUAL_VALUES_REMAIN_DISTINCT) {
    auto a_ptr = std::make_shared<CTestNode>(), b_ptr = std::make_shared<CTestNode>(),
         c_ptr = std::make_shared<CTestNode>();
    a_ptr->m_pChild = b_ptr;
    a_ptr->m_pNext = c_ptr.get();
    auto g = graph<F>(*a_ptr);
    auto& r = dynamic_cast<CTestNode&>(g.root());
    LO6RS_TEST_CHECK(g.size() == 3 && r.m_pChild && r.m_pNext && r.m_pChild.get() != r.m_pNext &&
                     r.m_pChild->m_value == r.m_pNext->m_value);
}
LO6RS_TEST_FORMAT_CASE(raw_and_shared_aliases_preserve_identity,
                       CRawAndSharedAliasesPreserveIdentity,
                       REGISTER_RAW_AND_SHARED_ALIASES_PRESERVE_IDENTITY) {
    CTestNode a;
    auto b_ptr = std::make_shared<CDerived>();
    a.m_pChild = b_ptr;
    a.m_pNext = b_ptr.get();
    auto g = graph<F>(a);
    auto& r = dynamic_cast<CTestNode&>(g.root());
    LO6RS_TEST_CHECK(g.size() == 2 && r.m_pChild.get() == r.m_pNext &&
                     dynamic_cast<CDerived*>(r.m_pNext));
}
LO6RS_TEST_FORMAT_CASE(self_reference_resolves_to_root, CSelfReferenceResolvesToRoot,
                       REGISTER_SELF_REFERENCE_RESOLVES_TO_ROOT) {
    CTestNode a;
    a.m_pNext = &a;
    auto g = graph<F>(a);
    auto& r = dynamic_cast<CTestNode&>(g.root());
    LO6RS_TEST_CHECK(g.size() == 1 && r.m_pNext == &r);
}
LO6RS_TEST_FORMAT_CASE(expired_weak_reference_remains_expired, CExpiredWeakReferenceRemainsExpired,
                       REGISTER_EXPIRED_WEAK_REFERENCE_REMAINS_EXPIRED) {
    CTestNode a;
    {
        auto b_ptr = std::make_shared<CTestNode>();
        a.m_pWeak = b_ptr;
    }
    auto g = graph<F>(a);
    LO6RS_TEST_CHECK(g.size() == 1 && dynamic_cast<CTestNode&>(g.root()).m_pWeak.expired());
}
LO6RS_TEST_FORMAT_CASE(shared_control_block_survives_graph_release,
                       CSharedControlBlockSurvivesGraphRelease,
                       REGISTER_SHARED_CONTROL_BLOCK_SURVIVES_GRAPH_RELEASE) {
    CTestNode a;
    a.m_pChild = std::make_shared<CDerived>();
    a.m_pChild->m_value = 9;
    std::shared_ptr<CTestNode> child_ptr;
    {
        auto g = graph<F>(a);
        child_ptr = dynamic_cast<CTestNode&>(g.root()).m_pChild;
    }
    LO6RS_TEST_CHECK(child_ptr && child_ptr->m_value == 9 &&
                     dynamic_cast<CDerived*>(child_ptr.get()));
}
LO6RS_TEST_FORMAT_CASE(address_identity_preserves_mixed_ownership,
                       CAddressIdentityPreservesMixedOwnership,
                       REGISTER_ADDRESS_IDENTITY_PRESERVES_MIXED_OWNERSHIP) {
    CTestNode a;
    a.m_pChild = std::make_shared<CTestNode>();
    a.m_pNext = a.m_pChild.get();
    a.m_pWeak = a.m_pChild;
    CContext c;
    c.identityEncoding() = ObjectIdentityEncoding::ADDRESS32;
    auto g = graph<F>(a, c);
    auto& r = dynamic_cast<CTestNode&>(g.root());
    LO6RS_TEST_CHECK(r.m_pChild && r.m_pChild.get() == r.m_pNext &&
                     r.m_pWeak.lock() == r.m_pChild && g.size() == 2);
}
LO6RS_TEST_FORMAT_CASE(external_reference_wrong_class_rejected_without_mutation,
                       CExternalReferenceWrongClassRejectedWithoutMutation,
                       REGISTER_EXTERNAL_REFERENCE_WRONG_CLASS_REJECTED_WITHOUT_MUTATION) {
    CTestNode a, b, target;
    a.m_pNext = &target;
    a.m_value = 9;
    CContext w;
    w.bind("target", target);
    COther other;
    CContext r;
    r.bind("target", other);
    LO6RS_TEST_REJECTS(load<F>(save<F>(a, w), b, r));
    LO6RS_TEST_CHECK(b.m_value == 3 && b.m_pNext == nullptr);
}
LO6RS_TEST_FORMAT_CASE(external_reference_missing_rejected_without_mutation,
                       CExternalReferenceMissingRejectedWithoutMutation,
                       REGISTER_EXTERNAL_REFERENCE_MISSING_REJECTED_WITHOUT_MUTATION) {
    CTestNode a, b, target;
    a.m_pNext = &target;
    a.m_value = 9;
    CContext w;
    w.bind("target", target);
    LO6RS_TEST_REJECTS(load<F>(save<F>(a, w), b));
    LO6RS_TEST_CHECK(b.m_value == 3 && b.m_pNext == nullptr);
}
LO6RS_TEST_FORMAT_CASE(sequential_stream_preserves_record_boundary,
                       CSequentialStreamPreservesRecordBoundary,
                       REGISTER_SEQUENTIAL_STREAM_PRESERVES_RECORD_BOUNDARY) {
    CTestNode a, b, c, d;
    a.m_value = 2;
    b.m_value = 9;
    std::stringstream s;
    write_object(s, a, format<F>());
    write_object(s, b, format<F>());
    read_object(s, c, format<F>());
    read_object(s, d, format<F>());
    LO6RS_TEST_CHECK(c.m_value == 2 && d.m_value == 9);
}
LO6RS_TEST_CASE(duplicate_external_identity_rejected,
                REGISTER_DUPLICATE_EXTERNAL_IDENTITY_REJECTED) {
    CTestNode a, b;
    CContext c;
    c.bind("one", a);
    LO6RS_TEST_REJECTS_AS(CError, c.bind("one", b));
    LO6RS_TEST_REJECTS_AS(CError, c.bind("two", a));
    LO6RS_TEST_CHECK(c.bindings().m_objects.at("one") == &a);
}
LO6RS_TEST_CASE(duplicate_identity_across_const_and_mutable_rejected,
                REGISTER_DUPLICATE_IDENTITY_ACROSS_CONST_AND_MUTABLE_REJECTED) {
    CTestNode a, b;
    CContext c;
    c.bind("one", std::as_const(a));
    LO6RS_TEST_REJECTS_AS(CError, c.bind("one", b));
    LO6RS_TEST_CHECK(c.bindings().m_constObjects.at("one") == &a);
}
LO6RS_TEST_CASE(reflected_type_checks_do_not_mutate_native_object,
                REGISTER_REFLECTED_TYPE_CHECKS_DO_NOT_MUTATE_NATIVE_OBJECT) {
    CTestNode a;
    auto& p = a.GetClassInfo().property("value");
    LO6RS_TEST_REJECTS(p.set(a, 11));
    LO6RS_TEST_REJECTS(p.set(a, 1.5));
    LO6RS_TEST_CHECK(a.m_value == 3);
}
LO6RS_TEST_CASE(inherited_property_applies_to_derived_instance,
                REGISTER_INHERITED_PROPERTY_APPLIES_TO_DERIVED_INSTANCE) {
    CDerived a;
    CTestNode::GetStaticClassInfo().property("value").set(a, 10);
    LO6RS_TEST_CHECK(a.m_value == 10 && a.m_extra == 7);
}
LO6RS_TEST_CASE(reflected_method_rejects_const_receiver,
                REGISTER_REFLECTED_METHOD_REJECTS_CONST_RECEIVER) {
    CTestNode a;
    LO6RS_TEST_REJECTS(a.GetClassInfo().method("add").invoke(std::as_const(a), {1}));
    LO6RS_TEST_CHECK(a.m_value == 3);
}
LO6RS_TEST_CASE(reflected_method_rejects_invalid_arguments_before_call,
                REGISTER_REFLECTED_METHOD_REJECTS_INVALID_ARGUMENTS_BEFORE_CALL) {
    CTestNode a;
    auto& method = a.GetClassInfo().method("add");
    LO6RS_TEST_REJECTS(method.invoke(a, {6}));
    LO6RS_TEST_REJECTS(method.invoke(a, {1, 2}));
    LO6RS_TEST_CHECK(a.m_value == 3);
}
LO6RS_TEST_CASE(editor_invalid_edit_does_not_discard_redo,
                REGISTER_EDITOR_INVALID_EDIT_DOES_NOT_DISCARD_REDO) {
    CTestNode a;
    editor::CSession e;
    e.select(a);
    e.edit("value", 7);
    LO6RS_TEST_CHECK(e.undo());
    LO6RS_TEST_REJECTS(e.edit("value", 11));
    LO6RS_TEST_CHECK(a.m_value == 3 && e.redo() && a.m_value == 7);
}
LO6RS_TEST_CASE(editor_new_edit_replaces_redo_branch,
                REGISTER_EDITOR_NEW_EDIT_REPLACES_REDO_BRANCH) {
    CTestNode a;
    editor::CSession e;
    e.select(a);
    e.edit("value", 7);
    LO6RS_TEST_CHECK(e.undo());
    e.edit("label", std::string("new"));
    LO6RS_TEST_CHECK(!e.redo() && a.m_value == 3 && a.m_label == "new");
}
LO6RS_TEST_CASE(editor_text_trailing_input_rejected, REGISTER_EDITOR_TEXT_TRAILING_INPUT_REJECTED) {
    CTestNode a;
    editor::CSession e;
    e.select(a);
    LO6RS_TEST_REJECTS(e.editText("value", "5 6"));
    LO6RS_TEST_CHECK(a.m_value == 3 && !e.undo());
}
LO6RS_TEST_CASE(editor_failed_nested_edit_is_atomic, REGISTER_EDITOR_FAILED_NESTED_EDIT_IS_ATOMIC) {
    CTestNode a;
    editor::CSession e;
    e.select(a);
    LO6RS_TEST_REJECTS(e.editPath("values", {1}, 11));
    LO6RS_TEST_CHECK(a.m_values == std::vector<int>({1, 2}) && !e.undo());
}
LO6RS_TEST_CASE(editor_insert_at_end_and_undo, REGISTER_EDITOR_INSERT_AT_END_AND_UNDO) {
    CTestNode a;
    editor::CSession e;
    e.select(a);
    e.insertElement("values", 2, 9);
    LO6RS_TEST_CHECK(a.m_values == std::vector<int>({1, 2, 9}));
    LO6RS_TEST_CHECK(e.undo() && a.m_values == std::vector<int>({1, 2}));
}
LO6RS_TEST_CASE(editor_invalid_erase_keeps_history, REGISTER_EDITOR_INVALID_ERASE_KEEPS_HISTORY) {
    CTestNode a;
    editor::CSession e;
    e.select(a);
    e.edit("value", 4);
    LO6RS_TEST_REJECTS(e.eraseElement("values", 2));
    LO6RS_TEST_CHECK(e.undo() && a.m_value == 3 && a.m_values == std::vector<int>({1, 2}));
}
LO6RS_TEST_CASE(editor_readonly_cannot_add_generic_field,
                REGISTER_EDITOR_READONLY_CANNOT_ADD_GENERIC_FIELD) {
    CTestNode a;
    editor::CSession e;
    e.select(std::as_const(a));
    LO6RS_TEST_REJECTS(e.addGenericText("Future", "1"));
    LO6RS_TEST_CHECK(a.genericProperties().empty());
}
LO6RS_TEST_CASE(editor_group_failure_releases_new_shared_owner,
                REGISTER_EDITOR_GROUP_FAILURE_RELEASES_NEW_SHARED_OWNER) {
    CTestNode a;
    auto b_ptr = std::make_shared<CTestNode>();
    std::weak_ptr<CTestNode> weak_ptr = b_ptr;
    editor::CSession e;
    e.select(a);
    LO6RS_TEST_REJECTS(e.transaction([&](auto& s) {
        s.edit("child", b_ptr);
        s.edit("value", 11);
    }));
    b_ptr.reset();
    LO6RS_TEST_CHECK(!a.m_pChild && weak_ptr.expired() && !e.undo());
}
LO6RS_TEST_CASE(editor_duplicate_independent_value_collection,
                REGISTER_EDITOR_DUPLICATE_INDEPENDENT_VALUE_COLLECTION) {
    CTestNode a;
    editor::CSession e;
    e.select(a);
    auto& b = dynamic_cast<CTestNode&>(e.duplicate("copy"));
    e.editPath("values", {0}, 9);
    LO6RS_TEST_CHECK(b.m_values[0] == 9 && a.m_values[0] == 1);
}
LO6RS_TEST_CASE(editor_expired_selection_reports_failure,
                REGISTER_EDITOR_EXPIRED_SELECTION_REPORTS_FAILURE) {
    editor::CSession e;
    auto a_ptr = std::make_unique<CTestNode>();
    e.select(*a_ptr);
    a_ptr.reset();
    LO6RS_TEST_REJECTS(e.inspect());
    LO6RS_TEST_REJECTS(e.edit("value", 4));
}
LO6RS_TEST_CASE(named_fields_can_be_reordered, REGISTER_NAMED_FIELDS_CAN_BE_REORDERED) {
    CTestNode a;
    load<CText>(R"({"Weak"="";"Child"="";"Next"="";"Values"=[];"Label"="reordered";"Value"=9;})",
                a);
    LO6RS_TEST_CHECK(a.m_value == 9 && a.m_label == "reordered" && a.m_values.empty());
}
LO6RS_TEST_CASE(unknown_property_with_known_programmatic_name_rejected,
                REGISTER_UNKNOWN_PROPERTY_WITH_KNOWN_PROGRAMMATIC_NAME_REJECTED) {
    CTestNode a;
    CContext c;
    c.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
    auto bytes = save<CText>(a);
    bytes.insert(bytes.find('}'), "\"value\" = 9;\n");
    LO6RS_TEST_REJECTS(load<CText>(bytes, a, c));
    LO6RS_TEST_CHECK(a.genericProperties().empty() && a.m_value == 3);
}
int main(int argc, char** argv_ptr) {
    return contracts::run(argc, argv_ptr);
}
