#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::serialization;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define LO6RS_TEST_THROWS(...)                                                                     \
    do {                                                                                           \
        bool caught_bool = false;                                                                  \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const CLegacyException&) {                                                                  \
            caught_bool = true;                                                                    \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                             \
    } while (false)
struct CItem : CObject {
    std::vector<int> m_first{8};
    LO6RS_DECLARE_CLASS(CItem, CObject);
};
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CItem, CUnknownItem, "UnknownItem", "Unknown Item")
struct CRecord : CObject {
    std::vector<int> m_first{1, 2}, m_second{3};
    std::vector<std::array<int, 2>> m_nested{{4, 5}};
    std::optional<int> m_maybe{6};
    std::vector<std::shared_ptr<CItem>> m_children{std::make_shared<CItem>()};
    LO6RS_DECLARE_CLASS(CRecord, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CItem, "Item", "Item")
LO6RS_PROPERTY_NAMED(m_first, "first", "First", sequence_type(integer_type<int>()));
LO6RS_PROFILE("old", "Old Item", {{"first", "Historical First"}});
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CRecord, "Record", "Record")
LO6RS_PROPERTY_NAMED(m_first, "first", "First", sequence_type(integer_type<int>()));
LO6RS_PROPERTY_NAMED(m_second, "second", "Second", sequence_type(integer_type<int>()));
LO6RS_PROPERTY_NAMED(m_nested, "nested", "Nested",
                     sequence_type(array_type<int, 2>(integer_type<int>())));
LO6RS_PROPERTY_NAMED(m_maybe, "maybe", "Maybe", optional_type(integer_type<int>()));
LO6RS_PROPERTY_NAMED(m_children, "children", "Children",
                     sequence_type(shared_object_type<CItem>()));
LO6RS_END_CLASS()
struct CDerivedItem : CItem {
    int m_extra{13};
    LO6RS_DECLARE_CLASS(CDerivedItem, CItem);
};
struct CHeaderRecord : CObject {
    std::vector<std::shared_ptr<CItem>> m_children{std::make_shared<CItem>(),
                                                   std::make_shared<CDerivedItem>(), nullptr};
    CItem m_embedded;
    CItem* m_pBorrowed{};
    LO6RS_DECLARE_CLASS(CHeaderRecord, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CDerivedItem, "DerivedItem", "Derived Item")
LO6RS_PROPERTY_NAMED(m_extra, "extra", "Extra", integer_type<int>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CHeaderRecord, "HeaderRecord", "Header Record")
LO6RS_PROPERTY_NAMED(m_children, "children", "Children",
                     sequence_type(shared_object_type<CItem>()));
LO6RS_PROPERTY_NAMED(m_embedded, "embedded", "Embedded", object_type<CItem>());
LO6RS_PROPERTY_NAMED(m_pBorrowed, "borrowed", "Borrowed", object_pointer_type<CItem>());
LO6RS_END_CLASS()
int main() {
    try {
        const auto& f = format<CContextualSequence>();
        LO6RS_TEST_CHECK(!f.m_pResultSequence);
        LO6RS_TEST_CHECK(!f.m_pResultFields);
        LO6RS_TEST_CHECK(format<CBinary>().m_pResultFields);
        LO6RS_TEST_CHECK(format<CWire>().m_pResultFields);
        LO6RS_TEST_CHECK(format<CText>().m_pResultFields);
        LO6RS_TEST_CHECK(format<CLegacyText>().m_pResultFields);
        LO6RS_TEST_CHECK(format<CBinary>().m_pResultSequence);
        LO6RS_TEST_CHECK(format<CWire>().m_pResultSequence);
        LO6RS_TEST_CHECK(format<CText>().m_pResultSequence);
        LO6RS_TEST_CHECK(format<CLegacyText>().m_pResultSequence);
        CRecord source;
        std::ostringstream out;
        write_tree(out, source, f);
        const auto bytes = out.str();
        std::string expected;
        auto u32 = [&](unsigned n) {
            for (int i = 0; i < 4; ++i)
                expected.push_back(static_cast<char>(n >> (i * 8)));
        };
        auto str = [&](std::string_view s) {
            u32(static_cast<unsigned>(s.size()));
            expected += s;
        };
        auto prefix = [&](char tag, char depth, char index) {
            expected += tag;
            expected += depth;
            expected += index;
        };
        str("Record");
        u32(2);
        prefix('A', 0, 0);
        u32(1);
        prefix('A', 0, 1);
        u32(2);
        u32(1);
        prefix('B', 0, 0);
        u32(3);
        u32(1);
        prefix('N', 0, 0);
        u32(2);
        prefix('N', 1, 0);
        u32(4);
        prefix('N', 1, 1);
        u32(5);
        u32(1);
        prefix('M', 0, 0);
        u32(6);
        u32(1);
        prefix('C', 0, 0);
        str("Item");
        u32(1);
        prefix('A', 0, 0);
        u32(8);
        LO6RS_TEST_CHECK(bytes == expected);
        std::istringstream in(expected);
        auto copy_ptr = std::dynamic_pointer_cast<CRecord>(read_tree(in, f));
        LO6RS_TEST_CHECK(copy_ptr && copy_ptr->m_first == source.m_first &&
                         copy_ptr->m_second == source.m_second &&
                         copy_ptr->m_nested == source.m_nested &&
                         copy_ptr->m_maybe == source.m_maybe &&
                         copy_ptr->m_children[0]->m_first == source.m_children[0]->m_first);
        for (char tag : {'A', 'B', 'N', 'M', 'C'}) {
            auto bad = expected;
            const auto pos = bad.find(std::string{tag, '\0', '\0'});
            LO6RS_TEST_CHECK(pos != std::string::npos);
            bad[pos] = 'X';
            std::istringstream broken(bad);
            LO6RS_TEST_THROWS(read_tree(broken, f));
        }
        for (std::size_t i = 0; i < expected.size(); ++i) {
            std::istringstream truncated(expected.substr(0, i));
            LO6RS_TEST_THROWS(read_tree(truncated, f));
        }
        CContext legacy;
        legacy.select(CItem::GetStaticClassInfo(), "old");
        CItem item;
        std::stringstream historical;
        write_object(historical, item, f, legacy);
        LO6RS_TEST_CHECK(historical.str() == std::string("\1\0\0\0H\0\0\10\0\0\0", 11));
        CItem target;
        target.m_first = {99};
        auto broken_item = historical.str();
        broken_item[4] = 'A';
        std::istringstream wrong_alias(broken_item);
        LO6RS_TEST_THROWS(read_object(wrong_alias, target, f, legacy));
        LO6RS_TEST_CHECK(target.m_first == std::vector<int>{99});
        read_object(historical, target, f, legacy);
        LO6RS_TEST_CHECK(target.m_first == std::vector<int>{8});
        CContext limited;
        limited.limits().m_maxCollection = 1;
        std::istringstream too_many(expected);
        LO6RS_TEST_THROWS(read_tree(too_many, f, limited));
        std::ostringstream no_partial;
        LO6RS_TEST_THROWS(write_tree(no_partial, source, f, limited));
        LO6RS_TEST_CHECK(no_partial.str().empty());
        std::stringstream raw;
        CCodec<std::vector<int>, CContextualSequence>::write(raw, {7}, {});
        LO6RS_TEST_CHECK(raw.str() == std::string("\1\0\0\0U\0\0\7\0\0\0", 11));
        LO6RS_TEST_CHECK(
            (CCodec<std::vector<int>, CContextualSequence>::read(raw, {}) == std::vector<int>{7}));
        std::stringstream graph;
        write_graph(graph, source, f);
        auto restored = read_graph(graph, f);
        LO6RS_TEST_CHECK(dynamic_cast<CRecord&>(restored.at(0)).m_children[0]->m_first ==
                         std::vector<int>{8});
        const auto& text = format<CContextualText>();
        std::ostringstream labelled;
        write_tree(labelled, item, text);
        const std::string expected_text =
            "\"Item\" {\n    \"First\" = [\n        A:8;\n    ];\n}\n";
        LO6RS_TEST_CHECK(labelled.str() == expected_text);
        std::istringstream text_in(expected_text);
        auto text_copy_ptr = std::dynamic_pointer_cast<CItem>(read_tree(text_in, text));
        LO6RS_TEST_CHECK(text_copy_ptr && text_copy_ptr->m_first == std::vector<int>{8});
        auto bad_text = expected_text;
        bad_text[bad_text.find("A:")] = 'B';
        std::istringstream wrong_text(bad_text);
        LO6RS_TEST_THROWS(read_tree(wrong_text, text));
        // Independent counted format: no contextual item hooks at all.
        const auto& counted = format<CContextualCount>();
        expected.clear();
        auto count = [&](char tag, char depth, unsigned n) {
            expected += tag;
            expected += depth;
            u32(n);
        };
        str("Record");
        count('A', 0, 2);
        u32(1);
        u32(2);
        count('B', 0, 1);
        u32(3);
        count('N', 0, 1);
        count('N', 1, 2);
        u32(4);
        u32(5);
        count('M', 0, 1);
        u32(6);
        count('C', 0, 1);
        str("Item");
        count('A', 0, 1);
        u32(8);
        std::ostringstream counted_out;
        write_tree(counted_out, source, counted);
        LO6RS_TEST_CHECK(counted_out.str() == expected);
        std::istringstream counted_in(expected);
        auto counted_copy_ptr = std::dynamic_pointer_cast<CRecord>(read_tree(counted_in, counted));
        LO6RS_TEST_CHECK(counted_copy_ptr && counted_copy_ptr->m_first == source.m_first &&
                         counted_copy_ptr->m_second == source.m_second &&
                         counted_copy_ptr->m_nested == source.m_nested &&
                         counted_copy_ptr->m_maybe == source.m_maybe &&
                         counted_copy_ptr->m_children[0]->m_first == source.m_children[0]->m_first);
        for (std::size_t i = 0; i < expected.size(); ++i) {
            std::istringstream truncated(expected.substr(0, i));
            LO6RS_TEST_THROWS(read_tree(truncated, counted));
        }
        auto wrong_count = expected;
        wrong_count[10] = 'B'; // first field label, after length-prefixed Record
        std::istringstream wrong_count_in(wrong_count);
        LO6RS_TEST_THROWS(read_tree(wrong_count_in, counted));
        auto excessive = expected;
        excessive[15] = char(0x7f); // high count byte
        std::istringstream excessive_in(excessive);
        LO6RS_TEST_THROWS(read_tree(excessive_in, counted));
        std::stringstream counted_alias;
        write_object(counted_alias, item, counted, legacy);
        LO6RS_TEST_CHECK(counted_alias.str() == std::string("H\0\1\0\0\0\10\0\0\0", 10));
        CItem count_target;
        count_target.m_first = {99};
        auto wrong_count_alias = counted_alias.str();
        wrong_count_alias[0] = 'A';
        std::istringstream wrong_count_alias_in(wrong_count_alias);
        LO6RS_TEST_THROWS(read_object(wrong_count_alias_in, count_target, counted, legacy));
        LO6RS_TEST_CHECK(count_target.m_first == std::vector<int>{99});
        read_object(counted_alias, count_target, counted, legacy);
        LO6RS_TEST_CHECK(count_target.m_first == std::vector<int>{8});
        std::stringstream raw_count;
        CCodec<std::vector<int>, CContextualCount>::write(raw_count, {7}, {});
        LO6RS_TEST_CHECK(raw_count.str() == std::string("U\0\1\0\0\0\7\0\0\0", 10));
        LO6RS_TEST_CHECK((CCodec<std::vector<int>, CContextualCount>::read(raw_count, {}) ==
                          std::vector<int>{7}));
        std::stringstream counted_graph;
        write_graph(counted_graph, source, counted);
        auto counted_restored = read_graph(counted_graph, counted);
        LO6RS_TEST_CHECK(dynamic_cast<CRecord&>(counted_restored.at(0)).m_children[0]->m_first ==
                         std::vector<int>{8});
        // Implied class names must not erase actual polymorphism, nullness,
        // or the distinction between owned, embedded and borrowed objects.
        const auto& implied = format<CImpliedClass>();
        CHeaderRecord headers;
        expected.clear();
        str("HeaderRecord");
        u32(3);
        const auto implied_offset = expected.size();
        expected += char(1);
        u32(1);
        u32(8);
        const auto derived_offset = expected.size();
        expected += char(2);
        str("DerivedItem");
        u32(1);
        u32(8);
        u32(13);
        expected += char(0);
        const auto embedded_offset = expected.size();
        expected += char(1);
        u32(1);
        u32(8);
        expected += char(0);
        std::ostringstream header_out;
        write_tree(header_out, headers, implied);
        LO6RS_TEST_CHECK(header_out.str() == expected);
        auto read_header = [&](std::string bytes, CContext options = {}) {
            std::istringstream input(std::move(bytes));
            return std::dynamic_pointer_cast<CHeaderRecord>(read_tree(input, implied, options));
        };
        auto header_copy_ptr = read_header(expected);
        LO6RS_TEST_CHECK(header_copy_ptr && header_copy_ptr->m_children.size() == 3 &&
                         header_copy_ptr->m_children[0]->m_first == std::vector<int>{8} &&
                         dynamic_cast<CDerivedItem&>(*header_copy_ptr->m_children[1]).m_extra ==
                             13 &&
                         !header_copy_ptr->m_children[2] &&
                         header_copy_ptr->m_embedded.m_first == std::vector<int>{8} &&
                         !header_copy_ptr->m_pBorrowed);
        for (std::size_t i = 0; i < expected.size(); ++i)
            LO6RS_TEST_THROWS(read_header(expected.substr(0, i)));
        auto malformed = expected;
        malformed[implied_offset] = char(3);
        LO6RS_TEST_THROWS(read_header(malformed));
        malformed = expected;
        malformed[embedded_offset] = char(0);
        LO6RS_TEST_THROWS(read_header(malformed));
        malformed = expected;
        malformed.back() = char(1);
        LO6RS_TEST_THROWS(read_header(malformed));
        malformed = expected;
        malformed.replace(derived_offset + 5, 11, "HeaderRecord");
        malformed[derived_offset + 1] = char(12);
        LO6RS_TEST_THROWS(read_header(malformed));
        CContext denied;
        denied.policy().m_allowGraphClass = [](const CClassInfo& cls) {
            return &cls != &CItem::GetStaticClassInfo();
        };
        LO6RS_TEST_THROWS(read_header(expected, denied));
        std::ostringstream denied_out;
        LO6RS_TEST_THROWS(write_tree(denied_out, headers, implied, denied));
        LO6RS_TEST_CHECK(denied_out.str().empty());
        std::stringstream alias_header;
        write_tree(alias_header, headers, implied, legacy);
        auto alias_copy_ptr = read_header(alias_header.str(), legacy);
        LO6RS_TEST_CHECK(alias_copy_ptr &&
                         alias_copy_ptr->m_children[0]->m_first == std::vector<int>{8});
        headers.m_pBorrowed = &headers.m_embedded;
        std::ostringstream borrowed_out;
        LO6RS_TEST_THROWS(write_tree(borrowed_out, headers, implied));
        LO6RS_TEST_CHECK(borrowed_out.str().empty());
        std::cout << "contextual sequence PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
