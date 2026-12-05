#include <lo6rs/serialization.hpp>
#include <sstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace lo6rs;
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            throw std::runtime_error(std::string(__FILE__) + ":" + std::to_string(__LINE__) +      \
                                     ": " #x);                                                     \
    } while (false)
#define THROWS(x)                                                                                  \
    do {                                                                                           \
        bool caught = false;                                                                       \
        try {                                                                                      \
            (void)(x);                                                                             \
        } catch (const std::exception&) {                                                          \
            caught = true;                                                                         \
        }                                                                                          \
        CHECK(caught);                                                                             \
    } while (false)
struct CBase : CObject {
    int health = 75;
    LO6RS_DECLARE_CLASS(CBase, CObject);
};
struct CDerived : CBase {
    std::string name = "Guard";
    LO6RS_DECLARE_CLASS(CDerived, CBase);
};
// Intentionally register child first.
LO6RS_BEGIN_CLASS_NAMED(CDerived, "Derived", "Derived Object")
LO6RS_PROPERTY(name, "Display Name", string_type());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CBase, "Base", "Base Object")
LO6RS_PROPERTY(health, "Current Health", integer_type<int>(0, 100));
LO6RS_PROFILE("legacy", "Legacy Base", {{"health", "Hit Points"}});
LO6RS_END_CLASS()
void reflection_tests() {
    auto& d = CDerived::staticClassInfo();
    auto& b = CBase::staticClassInfo();
    CHECK(d.parent() == &b);
    CHECK(d.isA(b));
    CHECK(!b.isA(d));
    CHECK(d.name().m_programmatic == "Derived");
    CHECK(d.name().m_human == "Derived Object");
    auto classes = class_registry();
    CHECK(std::find(classes.begin(), classes.end(), &b) <
          std::find(classes.begin(), classes.end(), &d));
    CHECK(&d == &CDerived::staticClassInfo());
    CDerived obj;
    CObject& o = obj;
    CHECK(&o.classInfo() == &d);
    auto& p = d.property("health");
    CHECK(p.name().m_human == "Current Health");
    CHECK(p.type().size() == sizeof(int));
    CHECK(p.get<int>(o) == 75);
    p.set<int>(o, 90);
    CHECK(obj.health == 90);
    THROWS(p.set<int>(o, 101));
    CHECK(obj.health == 90);
    THROWS(p.get<std::string>(o));
    THROWS(d.property("missing"));
    CBase only;
    THROWS(d.property("name").get<std::string>(only));
    obj.health = 25;
    CHECK(p.get<int>(o) == 25);
    auto x = integer_type<int>(0, 100), y = integer_type<int>(0, 200);
    CHECK(x->nativeType() == y->nativeType());
    CHECK(!y->equals(*x));
    CHECK(x->equals(*integer_type<int>(0, 100)));
}
void serialization_tests() {
    CDerived src;
    src.health = 42;
    src.name = "A \"guard\"\n";
    for (auto* f : serialization::formats()) {
        std::stringstream ss;
        serialization::CContext ctx;
        serialization::write_object(ss, src, *f, ctx);
        CDerived dst;
        dst.health = 1;
        dst.name = "other";
        serialization::read_object(ss, dst, *f, ctx);
        CHECK(dst.health == 42);
        CHECK(dst.name == src.name);
        if (f == &serialization::format<serialization::CText>()) {
            CHECK(ss.str().find("Current Health") != std::string::npos);
            CHECK(ss.str().find("Display Name") != std::string::npos);
            CHECK(ss.str().find("\"health\"") == std::string::npos);
        }
    }
    serialization::CContext legacy;
    legacy.select(CBase::staticClassInfo(), "legacy");
    std::stringstream ss;
    serialization::write_object(ss, src, serialization::format<serialization::CText>(), legacy);
    CHECK(ss.str().find("Hit Points") != std::string::npos);
    CHECK(ss.str().find("Current Health") == std::string::npos);
    CDerived dst;
    serialization::read_object(ss, dst, serialization::format<serialization::CText>(), legacy);
    CHECK(dst.health == 42);
    std::istringstream bad("{ \"Current Health\" = 999; \"Display Name\" = \"x\"; }");
    THROWS(serialization::read_object(bad, dst, serialization::format<serialization::CText>(), {}));
    CHECK(dst.health == 42);
    THROWS(legacy.select(CBase::staticClassInfo(), "missing"));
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
