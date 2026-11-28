#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::serialization;
#define CHECK(...) do { if (!(__VA_ARGS__)) throw std::runtime_error(#__VA_ARGS__); } while (false)
#define THROWS(...) do { bool caught = false; try { (void)(__VA_ARGS__); } catch (const Error&) { caught = true; } CHECK(caught); } while (false)
struct Item : CObject {
    std::vector<int> first{8};
    LO6RS_DECLARE_CLASS(Item, CObject);
};
LO6RS_DEFINE_UNKNOWN_OBJECT(Item, UnknownItem, "Unknown Item")
struct Record : CObject {
    std::vector<int> first{1,2}, second{3};
    std::vector<std::array<int,2>> nested{{4,5}};
    std::optional<int> maybe{6};
    std::vector<std::shared_ptr<Item>> children{std::make_shared<Item>()};
    LO6RS_DECLARE_CLASS(Record, CObject);
};
LO6RS_BEGIN_CLASS(Item, "Item")
LO6RS_PROPERTY(first, "First", sequence_type(integer_type<int>()));
LO6RS_PROFILE("old", "Old Item", {{"first", "Historical First"}});
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(Record, "Record")
LO6RS_PROPERTY(first, "First", sequence_type(integer_type<int>()));
LO6RS_PROPERTY(second, "Second", sequence_type(integer_type<int>()));
LO6RS_PROPERTY(nested, "Nested", sequence_type(array_type<int,2>(integer_type<int>())));
LO6RS_PROPERTY(maybe, "Maybe", optional_type(integer_type<int>()));
LO6RS_PROPERTY(children, "Children", sequence_type(shared_object_type<Item>()));
LO6RS_END_CLASS()
int main() {
    try {
        const auto& f = format<ContextualSequence>();
        Record source;
        std::ostringstream out;
        write_tree(out, source, f);
        const auto bytes = out.str();
        std::string expected;
        auto u32 = [&](unsigned n) { for (int i=0;i<4;++i) expected.push_back(static_cast<char>(n >> (i*8))); };
        auto str = [&](std::string_view s) { u32(s.size()); expected += s; };
        auto prefix = [&](char tag, char depth, char index) { expected += tag; expected += depth; expected += index; };
        str("Record");
        u32(2); prefix('A',0,0); u32(1); prefix('A',0,1); u32(2);
        u32(1); prefix('B',0,0); u32(3);
        u32(1); prefix('N',0,0); u32(2); prefix('N',1,0); u32(4); prefix('N',1,1); u32(5);
        u32(1); prefix('M',0,0); u32(6);
        u32(1); prefix('C',0,0); str("Item"); u32(1); prefix('A',0,0); u32(8);
        CHECK(bytes == expected);
        std::istringstream in(expected);
        auto copy = std::dynamic_pointer_cast<Record>(read_tree(in, f));
        CHECK(copy && copy->first == source.first && copy->second == source.second && copy->nested == source.nested && copy->maybe == source.maybe && copy->children[0]->first == source.children[0]->first);
        for (char tag : {'A','B','N','M','C'}) {
            auto bad = expected;
            const auto pos = bad.find(std::string{tag, '\0', '\0'});
            CHECK(pos != std::string::npos);
            bad[pos] = 'X';
            std::istringstream broken(bad);
            THROWS(read_tree(broken,f));
        }
        for (std::size_t i=0;i<expected.size();++i) {
            std::istringstream truncated(expected.substr(0,i));
            THROWS(read_tree(truncated,f));
        }
        Context legacy;
        legacy.select(Item::static_class_info(), "old");
        Item item;
        std::stringstream historical;
        write_object(historical, item, f, legacy);
        CHECK(historical.str() == std::string("\1\0\0\0H\0\0\10\0\0\0",11));
        Item target;
        target.first = {99};
        auto broken_item = historical.str();
        broken_item[4] = 'A';
        std::istringstream wrong_alias(broken_item);
        THROWS(read_object(wrong_alias, target, f, legacy));
        CHECK(target.first == std::vector<int>{99});
        read_object(historical, target, f, legacy);
        CHECK(target.first == std::vector<int>{8});
        Context limited;
        limited.max_collection = 1;
        std::istringstream too_many(expected);
        THROWS(read_tree(too_many, f, limited));
        std::ostringstream no_partial;
        THROWS(write_tree(no_partial, source, f, limited));
        CHECK(no_partial.str().empty());
        std::stringstream raw;
        Codec<std::vector<int>,ContextualSequence>::write(raw,{7},{});
        CHECK(raw.str() == std::string("\1\0\0\0U\0\0\7\0\0\0",11));
        CHECK((Codec<std::vector<int>,ContextualSequence>::read(raw,{}) == std::vector<int>{7}));
        std::stringstream graph;
        write_graph(graph, source, f);
        auto restored = read_graph(graph,f);
        CHECK(dynamic_cast<Record&>(restored.at(0)).children[0]->first == std::vector<int>{8});
        const auto& text = format<ContextualText>();
        std::ostringstream labelled;
        write_tree(labelled, item, text);
        const std::string expected_text = "\"Item\" {\n    \"First\" = [\n        A:8;\n    ];\n}\n";
        CHECK(labelled.str() == expected_text);
        std::istringstream text_in(expected_text);
        auto text_copy = std::dynamic_pointer_cast<Item>(read_tree(text_in, text));
        CHECK(text_copy && text_copy->first == std::vector<int>{8});
        auto bad_text = expected_text;
        bad_text[bad_text.find("A:")] = 'B';
        std::istringstream wrong_text(bad_text);
        THROWS(read_tree(wrong_text, text));
        std::cout << "contextual sequence PASS\n";
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
