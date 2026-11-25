#include <lorrs/reflection.hpp>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace lorrs;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string(__FILE__) + ":" + std::to_string(__LINE__) + ": " #x); } while(false)
#define THROWS(x) do { bool caught=false; try { (void)(x); } catch (const std::exception&) { caught=true; } CHECK(caught); } while(false)
struct Base : CObject {
    int health = 75;
    LORRS_DECLARE_CLASS(Base, CObject);
};
struct Derived : Base {
    std::string name = "Guard";
    LORRS_DECLARE_CLASS(Derived, Base);
};
// Intentionally register child first.
LORRS_BEGIN_CLASS(Derived, "Derived Object")
    LORRS_PROPERTY(name, "Display Name", string_type());
LORRS_END_CLASS()
LORRS_BEGIN_CLASS(Base, "Base Object")
    LORRS_PROPERTY(health, "Current Health", integer_type<int>(0, 100));
LORRS_END_CLASS()
void reflection_tests() {
    auto& d = Derived::static_class_info(); auto& b = Base::static_class_info();
    CHECK(d.parent() == &b); CHECK(d.is_a(b)); CHECK(!b.is_a(d));
    CHECK(d.name().programmatic == "Derived"); CHECK(d.name().human == "Derived Object");
    auto classes = class_registry();
    CHECK(std::find(classes.begin(), classes.end(), &b) < std::find(classes.begin(), classes.end(), &d));
    CHECK(&d == &Derived::static_class_info());
    Derived obj; CObject& o = obj; CHECK(&o.class_info() == &d);
    auto& p = d.property("health"); CHECK(p.name().human == "Current Health");
    CHECK(p.type().size() == sizeof(int)); CHECK(p.get<int>(o) == 75);
    p.set<int>(o, 90); CHECK(obj.health == 90);
    THROWS(p.set<int>(o, 101)); CHECK(obj.health == 90);
    THROWS(p.get<std::string>(o)); THROWS(d.property("missing"));
    Base only; THROWS(d.property("name").get<std::string>(only));
    obj.health = 25; CHECK(p.get<int>(o) == 25);
    auto x=integer_type<int>(0,100), y=integer_type<int>(0,200);
    CHECK(x->native_type() == y->native_type()); CHECK(!y->equals(*x)); CHECK(x->equals(*integer_type<int>(0,100)));
}
int main() { try { reflection_tests(); std::cout << "reflection: PASS\n"; } catch(const std::exception& e) { std::cerr << e.what() << '\n'; return 1; } }
