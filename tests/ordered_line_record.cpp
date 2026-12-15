#include <lo6rs/serialization/record_layout.hpp>
#include <lo6rs/stream/ordered_line_values.hpp>
#include <lo6rs/stream/record_layout.hpp>
#include <iostream>
#include <sstream>
#include <source_location>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool condition, std::source_location where = std::source_location::current()) {
    if (!condition)
        throw std::runtime_error("ordered line record check failed at " +
                                 std::to_string(where.line()));
}
template <class Action> void rejects(Action action) {
    try {
        action();
    } catch (const CLegacyException&) {
        return;
    } catch (const std::out_of_range&) {
        // Native semantic validators report range violations separately.
        return;
    }
    throw std::runtime_error("expected ordered line record rejection");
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
struct CAsset : CObject {
    int m_x = 3;
    int m_y = 4;
    std::string m_name = "old";
    std::optional<std::string> m_note = "old note";
    int m_hidden = 99;
    LO6RS_DECLARE_CLASS(CAsset, CObject);
};
LO6RS_BEGIN_CLASS(CAsset, "Asset")
LO6RS_PROPERTY(m_x, "X", integer_type<int>(0, 100));
LO6RS_PROPERTY(m_y, "Y", integer_type<int>(0, 100));
LO6RS_PROPERTY(m_name, "Name", string_type());
LO6RS_PROPERTY(m_note, "Note", optional_type(string_type()));
LO6RS_PROPERTY(m_hidden, "Hidden", integer_type<int>());
LO6RS_PROFILE(
    "first", "First",
    {{"m_x", "Horizontal"}, {"m_y", "Vertical"}, {"m_name", "Title"}, {"m_note", "Comment"}});
LO6RS_PROFILE(
    "second", "Second",
    {{"m_y", "Vertical"}, {"m_x", "Horizontal"}, {"m_name", "Title"}, {"m_note", "Comment"}});
LO6RS_END_CLASS()
COrderedLineGrammar grammar() {
    COrderedLineOptions options;
    options.m_lineEnding = "\r\n";
    options.m_separator = "::";
    options.m_nullToken = "NULL";
    return COrderedLineGrammar(options);
}
void exercise(bool asset) {
    auto syntax = grammar();
    CContext context;
    if (asset)
        context.knowledge().m_pAssetContext =
            memory::make_shared<CAssetContext>(CompatibilityMode::PERMISSIVE);
    context.select(CAsset::GetStaticClassInfo(), "first");
    CReflectedRecordLayout layout(CAsset::GetStaticClassInfo(), context);
    auto integer = record_ordered_line(syntax, "Point", record_scalar<int, CText>());
    auto text = record_ordered_line(syntax, "Name", record_remaining_text());
    auto note = record_ordered_optional_line(syntax, "Note", record_remaining_text());
    layout.value("Vertical", integer).value("Horizontal", integer).value("Title", text);
    rejects([&] { layout.prepare(); });
    layout.value("Comment", note);
    rejects([&] { layout.value("Hidden", integer); });
    rejects([&] { layout.value("Vertical", integer); });
    auto plan_ptr = layout.prepare();
    CAsset source, target;
    source.m_x = 12;
    source.m_y = 7;
    source.m_name = "a::b";
    source.m_note.reset();
    target.m_hidden = -8;
    const std::string bytes = "Point::7\r\nPoint::12\r\nName::a::b\r\nNote::NULL\r\n";
    check(plan_ptr->encodeObject(source, context) == bytes);
    CNonseekableInput buffer(bytes + "!");
    std::istream input(&buffer);
    plan_ptr->readObject(input, bytes.size(), target, context);
    check(input.get() == '!');
    check(target.m_x == 12 && target.m_y == 7 && target.m_name == "a::b" && !target.m_note &&
          target.m_hidden == -8);
    source.m_note = "";
    const auto empty = plan_ptr->encodeObject(source, context);
    check(empty == "Point::7\r\nPoint::12\r\nName::a::b\r\nNote::\r\n");
    std::istringstream empty_input(empty);
    plan_ptr->readObject(empty_input, empty.size(), target, context);
    check(target.m_note && target.m_note->empty());
    auto unchanged = [&] {
        check(target.m_x == 12 && target.m_y == 7 && target.m_name == "a::b" && target.m_note &&
              target.m_note->empty() && target.m_hidden == -8);
    };
    auto reject_read = [&](const std::string& bad, const CContext& options) {
        std::istringstream in(bad);
        rejects([&] { plan_ptr->readObject(in, bad.size(), target, options); });
        unchanged();
    };
    for (std::size_t n = 0; n < bytes.size(); ++n)
        reject_read(bytes.substr(0, n), context);
    for (const std::string bad : {"Point::8\r\nPoint::101\r\nName::x\r\nNote::\r\n",
                                  "Point::8x\r\nPoint::12\r\nName::x\r\nNote::\r\n",
                                  "Point::8\r\nOther::12\r\nName::x\r\nNote::\r\n",
                                  "Point::8\r\nPoint::12\r\nName::NULL\r\nNote::\r\n",
                                  "Point::8\nPoint::12\nName::x\nNote::\n",
                                  "Point::8\r\nPoint::12\r\nName::x\r\nNote::\r\nExtra::x\r\n"})
        reject_read(bad, context);
    auto limited = context;
    limited.limits().m_maxString = 8;
    reject_read(bytes, limited);
    rejects([&] { plan_ptr->encodeObject(source, limited); });
    limited = context;
    limited.limits().m_maxGraphBytes = bytes.size() - 1;
    reject_read(bytes, limited);
    source.m_note.reset();
    rejects([&] { plan_ptr->encodeObject(source, limited); });
    source.m_note = "NULL";
    rejects([&] { plan_ptr->encodeObject(source, context); });
    source.m_note = "line\nbreak";
    rejects([&] { plan_ptr->encodeObject(source, context); });
    source.m_note.reset();
    CContext other;
    if (asset)
        other.knowledge().m_pAssetContext =
            memory::make_shared<CAssetContext>(CompatibilityMode::PERMISSIVE);
    other.select(CAsset::GetStaticClassInfo(), "second");
    reject_read(bytes, other);
    reject_read(bytes, CContext{});
    CReflectedRecordLayout second_layout(CAsset::GetStaticClassInfo(), other);
    second_layout.value("Horizontal", integer)
        .value("Vertical", integer)
        .value("Title", text)
        .value("Comment", note);
    check(second_layout.encodeObject(source, other) ==
          "Point::12\r\nPoint::7\r\nName::a::b\r\nNote::NULL\r\n");
    check(!plan_ptr->binaryDescription());
    rejects([&] { record_ordered_line(syntax, "bad::name", record_remaining_text()); });
    rejects([&] { record_ordered_line(syntax, "bad:", record_remaining_text()); });
    rejects([&] { record_ordered_line(syntax, " Name", record_remaining_text()); });
    rejects([&] {
        record_ordered_optional_line(COrderedLineGrammar{}, "Name", record_remaining_text());
    });
}
struct CChildValue {
    int m_count{};
};
struct CParentValue {
    CChildValue m_first;
    std::optional<CChildValue> m_second;
    std::string m_tail;
};
struct COuterValue {
    CParentValue m_parent;
};
void nestedValues() {
    COrderedLineOptions options;
    options.m_indentUnit = "  ";
    options.m_nullToken = "NULL";
    const COrderedLineGrammar syntax(options);
    CStreamRecordLayout<CChildValue> child;
    child.value("count", &CChildValue::m_count,
                record_ordered_line(syntax, "Count", record_scalar<int, CText>()));
    CStreamRecordLayout<CParentValue> parent;
    parent
        .value("first", &CParentValue::m_first,
               record_ordered_block(syntax, "Child", "Value", child.asValue()))
        .value("second", &CParentValue::m_second,
               record_ordered_optional_block(syntax, "Child", "Value", child.asValue()))
        .value("tail", &CParentValue::m_tail,
               record_ordered_line(syntax, "Tail", record_remaining_text()));
    CStreamRecordLayout<COuterValue> outer;
    outer.value("parent", &COuterValue::m_parent,
                record_ordered_block(syntax, "Root", "Parent", parent.asValue()));
    COuterValue source{{{7}, CChildValue{9}, "done"}};
    const std::string bytes = "Root=Parent\n{\n  Child=Value\n  {\n    Count=7\n  }\n"
                              "  Child=Value\n  {\n    Count=9\n  }\n  Tail=done\n}\n";
    check(outer.encode(source) == bytes);
    CNonseekableInput buffer(bytes + "!");
    std::istream in(&buffer);
    const auto restored = outer.readPrefix(in);
    check(restored.m_parent.m_first.m_count == 7 && restored.m_parent.m_second &&
          restored.m_parent.m_second->m_count == 9 && restored.m_parent.m_tail == "done" &&
          in.get() == '!');
    source.m_parent.m_second.reset();
    const auto absent = outer.encode(source);
    check(absent.find("  Child=NULL\n") != std::string::npos);
    check(!outer.decode(absent).m_parent.m_second);
    for (std::size_t n = 0; n < bytes.size(); ++n)
        rejects([&] { outer.decode(bytes.substr(0, n)); });
    auto wrong = bytes;
    wrong.replace(wrong.find("Child=Value"), 11, "Child=Other");
    rejects([&] { outer.decode(wrong); });
    wrong = bytes;
    wrong.insert(wrong.find("    Count=7") + 12, "    Extra=x\n");
    rejects([&] { outer.decode(wrong); });
    rejects([&] { outer.decode(bytes + "Extra=x\n"); });
    auto limited = CContext{};
    limited.limits().m_maxGraphBytes = bytes.size() - 1;
    rejects([&] { outer.decode(bytes, limited); });
    source.m_parent.m_second = CChildValue{9};
    rejects([&] { outer.encode(source, limited); });
    limited = CContext{};
    limited.limits().m_maxDepth = 2;
    rejects([&] { outer.decode(bytes, limited); });
    rejects([&] { outer.encode(source, limited); });
    rejects([&] { record_ordered_block(syntax, "Child", "NULL", child.asValue()); });
    rejects([&] {
        record_ordered_optional_block(COrderedLineGrammar{}, "Child", "Value", child.asValue());
    });
}
} // namespace
int main() try {
    exercise(false);
    exercise(true);
    nestedValues();
    std::cout << "ordered line record tests passed\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
