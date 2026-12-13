#include <lo6rs/lo6rs.hpp>
#include <lo6rs/configured_stream.hpp>
#include <iostream>
#include <variant>

namespace lo6rs_test_variant_types {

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
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                    \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                             \
    } while (false)

using Choice = std::variant<int, std::string, int>;
struct CVariantRecord : CObject {
    Choice m_choice{std::in_place_index<0>, 1};
    std::variant<int, std::shared_ptr<CVariantRecord>> m_link{0};
    std::shared_ptr<CVariantRecord> m_pOther;
    LO6RS_DECLARE_CLASS(CVariantRecord, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CVariantRecord, "VariantRecord", "Variant Record")
LO6RS_PROPERTY_NAMED(m_choice, "choice", "Choice",
                     variant_type(integer_type<int>(1, 10, 3), string_type(),
                                  integer_type<int>(100, 200, 150)));
LO6RS_PROPERTY_NAMED(m_link, "link", "Link",
                     variant_type(integer_type<int>(), shared_object_type<CVariantRecord>()));
LO6RS_PROPERTY_NAMED(m_pOther, "other", "Other", shared_object_type<CVariantRecord>());
LO6RS_END_CLASS()

void check_graph(const CObject& object) {
    const auto& root = dynamic_cast<const CVariantRecord&>(object);
    LO6RS_TEST_CHECK(root.m_choice.index() == 2 && std::get<2>(root.m_choice) == 140);
    LO6RS_TEST_CHECK(root.m_link.index() == 1 && std::get<1>(root.m_link) == root.m_pOther);
    LO6RS_TEST_CHECK(root.m_pOther && std::get<1>(root.m_pOther->m_choice) == "child");
}

int run() {
    try {
        auto type_ptr = variant_type(integer_type<int>(1, 10, 3), string_type(),
                                     integer_type<int>(100, 200, 150));
        LO6RS_TEST_CHECK(type_ptr->kind() == TypeKind::VARIANT);
        LO6RS_TEST_CHECK(type_ptr->hasCapability<CVariantCapability>());
        LO6RS_TEST_CHECK(type_ptr->alternativeCount() == 3);
        LO6RS_TEST_CHECK(type_ptr->alternativeType(0)->numericBounds()->m_maximum == 10);
        LO6RS_TEST_CHECK(type_ptr->alternativeType(2)->numericBounds()->m_minimum == 100);
        LO6RS_TEST_THROWS(type_ptr->alternativeType(3));
        LO6RS_TEST_CHECK(std::get<0>(memory::any_cast<Choice>(type_ptr->defaultValue())) == 3);
        auto boxed = type_ptr->composeAlternative(2, 140);
        LO6RS_TEST_CHECK(type_ptr->activeAlternative(boxed) == 2);
        LO6RS_TEST_CHECK(memory::any_cast<int>(type_ptr->alternativeValue(boxed)) == 140);
        LO6RS_TEST_THROWS(type_ptr->composeAlternative(0, 140));
        LO6RS_TEST_THROWS(type_ptr->composeAlternative(2, 5));
        LO6RS_TEST_THROWS(type_ptr->composeAlternative(1, 140));
        LO6RS_TEST_THROWS(type_ptr->composeAlternative(3, 140));
        LO6RS_TEST_CHECK(!type_ptr->equals(*variant_type(integer_type<int>(1, 10, 3), string_type(),
                                                         integer_type<int>(100, 201, 150))));
        LO6RS_TEST_THROWS(variant_type(TypedType<int>{}, string_type()));
        for (auto format_ptr : formats()) {
            Choice target(std::in_place_index<1>, "original");
            std::stringstream bytes;
            type_ptr->writeValue(bytes, boxed, *format_ptr, {});
            type_ptr->read(bytes, &target, *format_ptr, {});
            LO6RS_TEST_CHECK(target == memory::any_cast<Choice>(boxed));
            for (std::size_t i = 0; i < bytes.str().size(); ++i) {
                std::istringstream truncated(bytes.str().substr(0, i));
                target.emplace<1>("original");
                LO6RS_TEST_THROWS(type_ptr->read(truncated, &target, *format_ptr, {}));
                LO6RS_TEST_CHECK(target.index() == 1 && std::get<1>(target) == "original");
            }
        }
        std::istringstream invalid("[99; 1;]");
        LO6RS_TEST_THROWS(type_ptr->readDefault(invalid, format<CText>(), {}));
        CVariantRecord root;
        root.m_choice.emplace<2>(140);
        root.m_pOther = std::make_shared<CVariantRecord>();
        root.m_pOther->m_choice.emplace<1>("child");
        root.m_link.emplace<1>(root.m_pOther);
        for (auto format_ptr : formats()) {
            std::stringstream bytes;
            write_graph(bytes, root, *format_ptr);
            auto graph = read_graph(bytes, *format_ptr);
            check_graph(graph.root());
        }
        CCompiledBinaryFormat binary(CBinaryConfiguration::dictionary());
        std::stringstream bytes;
        binary.writeGraph(bytes, root);
        auto graph = binary.readGraph(bytes);
        check_graph(graph.root());
        editor::CSession ed;
        ed.select(root);
        ed.edit("choice", type_ptr->composeAlternative(1, std::string("edited")));
        LO6RS_TEST_CHECK(std::get<1>(root.m_choice) == "edited" && ed.undo());
        LO6RS_TEST_CHECK(root.m_choice.index() == 2 && std::get<2>(root.m_choice) == 140);
        std::cout << "variant semantic types: pass\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
} // namespace lo6rs_test_variant_types

#undef LO6RS_TEST_CHECK
#undef LO6RS_TEST_THROWS

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_variant_types::run();
}
#endif
