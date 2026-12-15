#include <lo6rs/serialization.hpp>
#include <sstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace lo6rs;
#define LO6RS_TEST_CHECK(x)                                                                        \
    do {                                                                                           \
        if (!(x))                                                                                  \
            throw std::runtime_error(std::string(__FILE__) + ":" + std::to_string(__LINE__) +      \
                                     ": " #x);                                                     \
    } while (false)
#define LO6RS_TEST_THROWS(x)                                                                       \
    do {                                                                                           \
        bool caught_bool = false;                                                                  \
        try {                                                                                      \
            (void)(x);                                                                             \
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                    \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                             \
    } while (false)
struct CBase : CObject {
    int m_health = 75;
    LO6RS_DECLARE_CLASS(CBase, CObject);
};
struct CDerived : CBase {
    std::string m_name = "Guard";
    LO6RS_DECLARE_CLASS(CDerived, CBase);
};
// Intentionally register child first.
LO6RS_BEGIN_CLASS_NAMED(CDerived, "Derived", "Derived Object")
LO6RS_PROPERTY_NAMED(m_name, "name", "Display Name", string_type());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CBase, "Base", "Base Object")
LO6RS_PROPERTY_NAMED(m_health, "health", "Current Health", integer_type<int>(0, 100));
LO6RS_PROFILE("legacy", "Legacy Base", {{"health", "Hit Points"}});
LO6RS_END_CLASS()
void reflection_tests() {
    auto& d = CDerived::GetStaticClassInfo();
    auto& b = CBase::GetStaticClassInfo();
    LO6RS_TEST_CHECK(d.parent() == &b);
    LO6RS_TEST_CHECK(d.isA(b));
    LO6RS_TEST_CHECK(!b.isA(d));
    LO6RS_TEST_CHECK(d.name().m_programmatic == "Derived");
    LO6RS_TEST_CHECK(d.name().m_human == "Derived Object");
    auto classes = class_registry();
    LO6RS_TEST_CHECK(std::find(classes.begin(), classes.end(), &b) <
                     std::find(classes.begin(), classes.end(), &d));
    LO6RS_TEST_CHECK(&d == &CDerived::GetStaticClassInfo());
    CDerived obj;
    CObject& o = obj;
    LO6RS_TEST_CHECK(&o.GetClassInfo() == &d);
    auto& p = d.property("health");
    LO6RS_TEST_CHECK(p.name().m_human == "Current Health");
    LO6RS_TEST_CHECK(p.type().size() == sizeof(int));
    LO6RS_TEST_CHECK(p.get<int>(o) == 75);
    p.set<int>(o, 90);
    LO6RS_TEST_CHECK(obj.m_health == 90);
    LO6RS_TEST_THROWS(p.set<int>(o, 101));
    LO6RS_TEST_CHECK(obj.m_health == 90);
    LO6RS_TEST_THROWS(p.get<std::string>(o));
    LO6RS_TEST_THROWS(d.property("missing"));
    CBase only;
    LO6RS_TEST_THROWS(d.property("name").get<std::string>(only));
    obj.m_health = 25;
    LO6RS_TEST_CHECK(p.get<int>(o) == 25);
    auto x_ptr = integer_type<int>(0, 100), y_ptr = integer_type<int>(0, 200);
    LO6RS_TEST_CHECK(x_ptr->nativeType() == y_ptr->nativeType());
    LO6RS_TEST_CHECK(x_ptr->nativeType() == ilcpl::type_id<int>());
    LO6RS_TEST_CHECK(x_ptr->nativeType() != ilcpl::type_id<unsigned int>());
    LO6RS_TEST_CHECK(x_ptr->nativeType() != ilcpl::type_id<const int>());
    LO6RS_TEST_CHECK(!y_ptr->equals(*x_ptr));
    LO6RS_TEST_CHECK(x_ptr->equals(*integer_type<int>(0, 100)));
}
void serialization_tests() {
    CDerived src;
    src.m_health = 42;
    src.m_name = "A \"guard\"\n";
    for (auto* f_ptr : serialization::formats()) {
        std::stringstream ss;
        serialization::CContext ctx;
        serialization::write_object(ss, src, *f_ptr, ctx);
        CDerived dst;
        dst.m_health = 1;
        dst.m_name = "other";
        serialization::read_object(ss, dst, *f_ptr, ctx);
        LO6RS_TEST_CHECK(dst.m_health == 42);
        LO6RS_TEST_CHECK(dst.m_name == src.m_name);
        if (f_ptr == &serialization::format<serialization::CText>()) {
            LO6RS_TEST_CHECK(ss.str().find("Current Health") != std::string::npos);
            LO6RS_TEST_CHECK(ss.str().find("Display Name") != std::string::npos);
            LO6RS_TEST_CHECK(ss.str().find("\"health\"") == std::string::npos);
        }
    }
    serialization::CContext legacy;
    legacy.select(CBase::GetStaticClassInfo(), "legacy");
    std::stringstream ss;
    serialization::write_object(ss, src, serialization::format<serialization::CText>(), legacy);
    LO6RS_TEST_CHECK(ss.str().find("Hit Points") != std::string::npos);
    LO6RS_TEST_CHECK(ss.str().find("Current Health") == std::string::npos);
    CDerived dst;
    serialization::read_object(ss, dst, serialization::format<serialization::CText>(), legacy);
    LO6RS_TEST_CHECK(dst.m_health == 42);
    std::istringstream bad("{ \"Current Health\" = 999; \"Display Name\" = \"x\"; }");
    LO6RS_TEST_THROWS(
        serialization::read_object(bad, dst, serialization::format<serialization::CText>(), {}));
    LO6RS_TEST_CHECK(dst.m_health == 42);
    LO6RS_TEST_THROWS(legacy.select(CBase::GetStaticClassInfo(), "missing"));
}
int main() {
    try {
        reflection_tests();
        serialization_tests();
        std::cout << "reflection: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
