#include <lo6rs/serialization/asset_context.hpp>
#include <lo6rs/serialization/ordered_object_values.hpp>
#include <iostream>
#include <source_location>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool condition, std::source_location where = std::source_location::current()) {
    if (!condition)
        throw std::runtime_error("ordered object check failed at line " +
                                 std::to_string(where.line()));
}
template <class Action> void rejects(Action action) {
    try {
        action();
    } catch (const CLegacyException&) {
        return;
    } catch (const std::out_of_range&) {
        return;
    }
    throw std::runtime_error("expected ordered object rejection");
}
class CNonseekableInput : public std::stringbuf {
public:
    explicit CNonseekableInput(std::string bytes) : std::stringbuf(std::move(bytes)) {}

private:
    pos_type seekoff(off_type, std::ios_base::seekdir, std::ios_base::openmode) override {
        return pos_type(off_type(-1));
    }
    pos_type seekpos(pos_type, std::ios_base::openmode) override {
        return pos_type(off_type(-1));
    }
};
struct CBase : CObject {
    int m_count = 1, m_hidden = 99;
    LO6RS_DECLARE_CLASS(CBase, CObject);
};
LO6RS_BEGIN_CLASS(CBase, "Base")
LO6RS_PROPERTY(m_count, "Count", integer_type<int>(0, 100));
LO6RS_PROPERTY(m_hidden, "Hidden", integer_type<int>());
LO6RS_PROFILE("short", "Short", {{"m_count", "Count"}});
LO6RS_END_CLASS()
int first_constructions = 0;
int first_live = 0;
struct CFirst : CBase {
    int m_detail = 3;
    CFirst() {
        ++first_constructions;
        ++first_live;
    }
    ~CFirst() override {
        --first_live;
    }
    LO6RS_DECLARE_CLASS(CFirst, CBase);
};
LO6RS_BEGIN_CLASS(CFirst, "First")
LO6RS_PROPERTY(m_detail, "Detail", integer_type<int>(0, 100));
LO6RS_PROFILE("alternate", "Alternate", {{"m_detail", "DifferentDetail"}});
LO6RS_END_CLASS()
struct CSecond : CBase {
    std::string m_label;
    LO6RS_DECLARE_CLASS(CSecond, CBase);
};
LO6RS_BEGIN_CLASS(CSecond, "Second")
LO6RS_PROPERTY(m_label, "Label", string_type());
LO6RS_PROFILE("alternate", "Alternate", {{"m_label", "DifferentLabel"}});
LO6RS_END_CLASS()
struct CCollectionValue {
    std::vector<std::unique_ptr<CObject>> m_children;
    int m_tail{};
};
struct CParentValue {
    std::unique_ptr<CObject> m_first, m_second;
    int m_tail{};
};
void exercise(bool asset) {
    COrderedLineOptions options;
    options.m_indentUnit = "  ";
    options.m_nullToken = "NULL";
    const COrderedLineGrammar grammar(options);
    CContext context;
    if (asset)
        context.knowledge().m_pAssetContext =
            memory::make_shared<CAssetContext>(CompatibilityMode::PERMISSIVE);
    context.select(CBase::GetStaticClassInfo(), "short");
    const auto count = record_ordered_line(grammar, "Count", record_scalar<int, CText>());
    auto first_ptr =
        memory::make_shared<CReflectedRecordLayout>(CFirst::GetStaticClassInfo(), context);
    first_ptr->value("Detail", record_ordered_line(grammar, "Detail", record_scalar<int, CText>()))
        .value("Count", count);
    CReflectedRecordLayout second(CSecond::GetStaticClassInfo(), context);
    second.value("Count", count)
        .value("Label", record_ordered_line(grammar, "Label", record_remaining_text()));
    const auto& base = CBase::GetStaticClassInfo();
    std::vector<COrderedObjectAlternative> alternatives{{"a", first_ptr}, {"b", second.prepare()}};
    const auto codec = record_ordered_object(grammar, "Child", base, alternatives, true);
    check(!codec.binaryDescription());
    CStreamRecordLayout<CParentValue> parent;
    parent.value("first", &CParentValue::m_first, codec)
        .value("second", &CParentValue::m_second, codec)
        .value("tail", &CParentValue::m_tail,
               record_ordered_line(grammar, "Tail", record_scalar<int, CText>()));
    first_ptr->checkValues([](const auto&) { throw CLegacyException("changed builder"); });
    CParentValue source;
    auto first = std::make_unique<CFirst>();
    first->m_count = 7;
    first->m_detail = 8;
    first->m_hidden = -1;
    source.m_first = std::move(first);
    auto other = std::make_unique<CSecond>();
    other->m_count = 12;
    other->m_label = "some=value";
    source.m_second = std::move(other);
    source.m_tail = 19;
    const std::string bytes = "Child=a\n{\n  Detail=8\n  Count=7\n}\nChild=b\n{\n  Count=12\n"
                              "  Label=some=value\n}\nTail=19\n";
    check(parent.encode(source, context) == bytes);
    auto read = [&](std::istream& in, const CContext& c, bool exact) {
        return read_asset_document(in, c, [&](auto& input, const auto& active) {
            auto result = parent.readPrefix(input, active);
            if (exact && input.rdbuf()->sgetc() != EOF)
                throw CLegacyException("extra document bytes");
            return result;
        });
    };
    auto decode = [&](const std::string& data, const CContext& c) {
        std::istringstream in(data);
        return read(in, c, true);
    };
    CNonseekableInput buffer(bytes + "!");
    std::istream in(&buffer);
    auto restored = read(in, context, false);
    check(in.get() == '!');
    check(&restored.m_first->GetClassInfo() == &CFirst::GetStaticClassInfo());
    check(&restored.m_second->GetClassInfo() == &CSecond::GetStaticClassInfo());
    const auto& restored_first = static_cast<const CFirst&>(*restored.m_first);
    const auto& restored_second = static_cast<const CSecond&>(*restored.m_second);
    check(restored_first.m_count == 7 && restored_first.m_detail == 8 &&
          restored_first.m_hidden == 99);
    check(restored_second.m_count == 12 && restored_second.m_label == "some=value" &&
          restored.m_tail == 19);
    check(parent.encode(restored, context) == bytes);
    const auto live = first_live;
    for (std::size_t n = 0; n < bytes.size(); ++n) {
        rejects([&] { decode(bytes.substr(0, n), context); });
        check(first_live == live);
    }
    auto reject_before_factory = [&](std::string bad, const CContext& c) {
        const auto count_before = first_constructions;
        rejects([&] { decode(bad, c); });
        check(first_constructions == count_before && first_live == live);
    };
    reject_before_factory("Child=First\n{\n  Detail=8\n  Count=7\n}\n", context);
    reject_before_factory("Other=a\n{\n  Detail=8\n  Count=7\n}\n", context);
    reject_before_factory(bytes, CContext{});
    auto limited = context;
    limited.limits().m_maxDepth = 1;
    reject_before_factory(bytes, limited);
    rejects([&] { parent.encode(source, limited); });
    limited = context;
    limited.limits().m_maxGraphBytes = bytes.size() - 1;
    rejects([&] { decode(bytes, limited); });
    rejects([&] { parent.encode(source, limited); });
    auto bad = bytes;
    bad.replace(bad.find("Detail=8"), 8, "Detail=101");
    rejects([&] { decode(bad, context); });
    rejects([&] { decode(bytes + "Extra=x\n", context); });
    check(first_live == live);
    if (asset) {
        rejects([&] { parent.decode(bytes, context); });
        auto staged = context;
        staged.policy().m_prepareAssetRead = [](const CContext& active) {
            active.selectCompatibility(CFirst::GetStaticClassInfo(), "alternate");
        };
        reject_before_factory(bytes, staged);
        check(!context.selectedProfile(CFirst::GetStaticClassInfo()));
        staged.policy().m_prepareAssetRead = [](const CContext& active) {
            active.selectCompatibility(CSecond::GetStaticClassInfo(), "alternate");
        };
        const auto count_before = first_constructions;
        rejects([&] { decode(bytes, staged); });
        check(first_constructions == count_before + 1 && first_live == live);
        check(!context.selectedProfile(CSecond::GetStaticClassInfo()));
        check(context.compatibilityMode() == CompatibilityMode::PERMISSIVE);
        check(parent.encode(source, context) == bytes);
    }
    // Variable cardinality is a previously declared count, not a tag search
    // or an unbounded read-until-failure loop. Null slots count as elements.
    CStreamRecordLayout<CCollectionValue> collection;
    CStreamRecordLocal<std::size_t> size;
    collection
        .local("count", size,
               record_ordered_line(grammar, "Count", record_scalar<std::size_t, CText>()),
               [](const CCollectionValue& value) { return value.m_children.size(); })
        .valueFrom("children", &CCollectionValue::m_children, size,
                   [codec](std::size_t n) {
                       return record_sequence<std::vector<std::unique_ptr<CObject>>>(n, codec);
                   })
        .value("tail", &CCollectionValue::m_tail,
               record_ordered_line(grammar, "Tail", record_scalar<int, CText>()));
    CCollectionValue items;
    items.m_children.push_back(std::move(source.m_first));
    items.m_children.emplace_back();
    items.m_children.push_back(std::move(source.m_second));
    items.m_tail = 19;
    const std::string collection_bytes = "Count=3\nChild=a\n{\n  Detail=8\n  Count=7\n}\n"
                                         "Child=NULL\nChild=b\n{\n  Count=12\n"
                                         "  Label=some=value\n}\nTail=19\n";
    check(collection.encode(items, context) == collection_bytes);
    auto decode_collection = [&](const std::string& data, const CContext& c) {
        std::istringstream input(data);
        return read_asset_document(input, c, [&](auto& bounded, const auto& active) {
            auto result = collection.readPrefix(bounded, active);
            if (bounded.rdbuf()->sgetc() != EOF)
                throw CLegacyException("extra collection bytes");
            return result;
        });
    };
    auto restored_items = decode_collection(collection_bytes, context);
    check(restored_items.m_children.size() == 3 && !restored_items.m_children[1] &&
          restored_items.m_children[0]->GetClassInfo().isA(base) &&
          &restored_items.m_children[2]->GetClassInfo() == &CSecond::GetStaticClassInfo());
    check(collection.encode(restored_items, context) == collection_bytes);
    for (const std::string declared : {"0", "2", "4", "10000000"}) {
        auto wrong = collection_bytes;
        wrong.replace(6, 1, declared);
        rejects([&] { decode_collection(wrong, context); });
    }
    // A bounded Array block supplies an exact extent instead of a count.
    CStreamRecordLayout<CCollectionValue> uncounted;
    uncounted
        .value("children", &CCollectionValue::m_children,
               record_ordered_block_sequence<std::vector<std::unique_ptr<CObject>>>(
                   grammar, "Children", "Array", codec, 0, 3))
        .value("tail", &CCollectionValue::m_tail,
               record_ordered_line(grammar, "Tail", record_scalar<int, CText>()));
    const std::string uncounted_bytes =
        "Children=Array\n{\n  Child=a\n  {\n    Detail=8\n    Count=7\n  }\n"
        "  Child=NULL\n  Child=b\n  {\n    Count=12\n    Label=some=value\n  }\n}\nTail=19\n";
    check(uncounted.encode(items, context) == uncounted_bytes);
    auto read_uncounted = [&](std::istream& input, const CContext& c, bool exact) {
        return read_asset_document(input, c, [&](auto& bounded, const auto& active) {
            auto result = uncounted.readPrefix(bounded, active);
            if (exact && bounded.rdbuf()->sgetc() != EOF)
                throw CLegacyException("extra uncounted collection bytes");
            return result;
        });
    };
    auto decode_uncounted = [&](const std::string& data, const CContext& c) {
        std::istringstream input(data);
        return read_uncounted(input, c, true);
    };
    CNonseekableInput uncounted_buffer(uncounted_bytes + "!");
    std::istream uncounted_input(&uncounted_buffer);
    auto uncounted_items = read_uncounted(uncounted_input, context, false);
    check(uncounted_input.get() == '!' && uncounted_items.m_children.size() == 3 &&
          !uncounted_items.m_children[1] &&
          &uncounted_items.m_children[0]->GetClassInfo() == &CFirst::GetStaticClassInfo() &&
          &uncounted_items.m_children[2]->GetClassInfo() == &CSecond::GetStaticClassInfo());
    check(uncounted.encode(uncounted_items, context) == uncounted_bytes);
    const auto uncounted_live = first_live;
    for (std::size_t n = 0; n < uncounted_bytes.size(); ++n) {
        rejects([&] { decode_uncounted(uncounted_bytes.substr(0, n), context); });
        check(first_live == uncounted_live);
    }
    auto unknown = uncounted_bytes;
    unknown.replace(unknown.find("Child=b"), 7, "Child=z");
    rejects([&] { decode_uncounted(unknown, context); });
    auto extra = uncounted_bytes;
    extra.insert(extra.find("  Child=b"), "  Child=NULL\n");
    rejects([&] { decode_uncounted(extra, context); });
    check(first_live == uncounted_live);
    if (asset) {
        auto staged = context;
        staged.policy().m_prepareAssetRead = [](const CContext& active) {
            active.selectCompatibility(CSecond::GetStaticClassInfo(), "alternate");
        };
        rejects([&] { decode_uncounted(uncounted_bytes, staged); });
        check(first_live == uncounted_live &&
              !context.selectedProfile(CSecond::GetStaticClassInfo()));
    }
    check(decode_uncounted("Children=Array\n{\n}\nTail=19\n", context).m_children.empty());
    rejects([&] { decode_uncounted("Children=NULL\nTail=19\n", context); });
    rejects([&] {
        (void)record_ordered_block_sequence<std::vector<std::unique_ptr<CObject>>>(
            grammar, "Children", "Array", codec, 2, 1);
    });
    items.m_children.emplace_back();
    rejects([&] { (void)uncounted.encode(items, context); });
    items.m_children.pop_back();

    items.m_children.clear();
    check(collection.encode(items, context) == "Count=0\nTail=19\n");
    check(decode_collection("Count=0\nTail=19\n", context).m_children.empty());
    source.m_first.reset();
    source.m_second.reset();
    check(parent.encode(source, context) == "Child=NULL\nChild=NULL\nTail=19\n");
    auto empty = decode(parent.encode(source, context), context);
    check(!empty.m_first && !empty.m_second && empty.m_tail == 19);
    source.m_first = std::make_unique<CBase>();
    rejects([&] { parent.encode(source, context); });
    CStreamRecordLayout<CParentValue> required;
    required.value("first", &CParentValue::m_first,
                   record_ordered_object(grammar, "Child", base, alternatives));
    source.m_first.reset();
    rejects([&] { required.encode(source, context); });
    std::istringstream null_input("Child=NULL\n");
    rejects([&] {
        read_asset_document(null_input, context, [&](auto& input, const auto& active) {
            return required.readPrefix(input, active);
        });
    });
    rejects([&] { record_ordered_object(grammar, "Child", base, {}); });
    rejects([&] { record_ordered_object(grammar, "Child", base, {{"a", {}}}); });
    rejects([&] { record_ordered_object(grammar, "Child", base, {{"NULL", first_ptr}}); });
    rejects([&] {
        record_ordered_object(grammar, "Child", base, {{"a", first_ptr}, {"a", second.prepare()}});
    });
    rejects([&] {
        record_ordered_object(grammar, "Child", base, {{"a", first_ptr}, {"b", first_ptr}});
    });
    rejects([&] {
        record_ordered_object(grammar, "Child", CSecond::GetStaticClassInfo(), alternatives);
    });
    rejects(
        [&] { record_ordered_object(COrderedLineGrammar{}, "Child", base, alternatives, true); });
    auto incomplete =
        memory::make_shared<CReflectedRecordLayout>(CFirst::GetStaticClassInfo(), context);
    rejects([&] { record_ordered_object(grammar, "Child", base, {{"a", incomplete}}); });
}
} // namespace
int main() try {
    exercise(false);
    exercise(true);
    check(first_live == 0);
    std::cout << "ordered object value tests passed\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
