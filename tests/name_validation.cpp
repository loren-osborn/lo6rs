#include <lo6rs/reflection/scalar_types.hpp>
#include <lo6rs/reflection/enumeration.hpp>
#include <lo6rs/reflection/class_info.hpp>
#include <lo6rs/lists/value_list.hpp>
#include <lo6rs/resources/basic_list.hpp>
#include <iostream>

using namespace lo6rs;
using namespace lo6rs::resources;

#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
template <class F> void rejects(F action) {
    try {
        action();
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error("expected invalid_argument");
}
struct CTag {
    using Dependencies = CDependencies<>;
};
struct CTestObject : CObject {
    LO6RS_DECLARE_NATIVE_CAST(CTestObject, CObject);
    int m_number = 0;
    int method() const {
        return m_number;
    }
};
enum class Choice { ONE };

int main() try {
    DynamicResourceList<int, CTag> catalog({"catalog", "Catalog"});
    CList<int> ordinary({"ordinary", "Ordinary"});
    CClassInfo info({"test", "Test"}, nullptr);
    auto load = [] { return std::make_unique<int>(3); };
    for (bool human_bool : {false, true}) {
        CName bad{"bad", "Bad"};
        (human_bool ? bad.m_human : bad.m_programmatic).clear();
        rejects([&] { catalog.append(bad, load); });
        rejects([&] { ordinary.insert(bad, 1); });
        rejects([&] { CList<int> list(bad); });
        rejects([&] { CClassInfo cls(bad, nullptr); });
        rejects([&] { CProperty p(bad, &CTestObject::m_number, integer_type<int>()); });
        rejects([&] { info.addMethod(bad, &CTestObject::method, integer_type<int>()); });
        rejects([&] { info.addProfile(bad, {}); });
        rejects([&] { info.addProfile({"profile", "Profile"}, {}, bad); });
        rejects([&] { enum_type<Choice>({{Choice::ONE, bad}}); });
        LO6RS_TEST_CHECK(catalog.size() == 0 && ordinary.size() == 0);
        LO6RS_TEST_CHECK(info.profiles().empty() && info.ownMethods().empty());
    }
    CName valid{"valid", "Valid"};
    LO6RS_TEST_CHECK(catalog.append(valid, load) == 0);
    valid.m_programmatic.clear();
    LO6RS_TEST_CHECK(catalog.itemName(0).m_programmatic == "valid");
    LO6RS_TEST_CHECK(catalog.findId("valid") == 0 && !catalog.resident(0));
    std::cout << "name validation PASS\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
