#include <lo6rs/serialization.hpp>
#include <iostream>
#include <sstream>
#include <stdexcept>
using namespace lo6rs;
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            throw std::runtime_error(#x);                                                          \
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
struct Point {
    int x{}, y{};
    bool operator==(const Point&) const = default;
};
namespace lo6rs::serialization {
template <class F> struct CCodec<Point, F> {
    static void write(std::ostream& s, const Point& p, const CContext& c) {
        F::begin_write(s);
        F::field_write(s, "X");
        CCodec<int, F>::write(s, p.x, c);
        F::field_end_write(s);
        F::field_write(s, "Y");
        CCodec<int, F>::write(s, p.y, c);
        F::field_end_write(s);
        F::end_write(s);
    }
    static Point read(std::istream& s, const CContext& c) {
        F::begin_read(s);
        F::field_read(s, "X");
        auto x = CCodec<int, F>::read(s, c);
        F::field_end_read(s);
        F::field_read(s, "Y");
        auto y = CCodec<int, F>::read(s, c);
        F::field_end_read(s);
        F::end_read(s);
        return {x, y};
    }
};
} // namespace lo6rs::serialization
enum class Mood : int { calm = 1, alert = 4 };
struct Weapon;
struct Actor : CObject {
    Weapon* weapon = nullptr;
    Point point{2, 3};
    std::array<int, 2> ratings{3, 4};
    std::optional<int> bonus{3};
    Mood mood = Mood::alert;
    LO6RS_DECLARE_CLASS(Actor, CObject);
};
struct Weapon : CObject {
    Actor* owner = nullptr;
    LO6RS_DECLARE_CLASS(Weapon, CObject);
};
struct Sword : Weapon {
    LO6RS_DECLARE_CLASS(Sword, Weapon);
};
LO6RS_DEFINE_UNKNOWN_OBJECT(Actor, UnknownActor, "Unknown Actor")
LO6RS_DEFINE_UNKNOWN_OBJECT(Weapon, UnknownWeapon, "Unknown Weapon")
LO6RS_BEGIN_CLASS(Actor, "Actor")
LO6RS_PROPERTY(weapon, "Weapon", object_pointer_type<Weapon>());
LO6RS_PROPERTY(point, "Location", value_type<Point>());
LO6RS_PROPERTY(ratings, "Ratings", array_type<int, 2>(integer_type<int>(0, 10)));
LO6RS_PROPERTY(bonus, "Bonus", optional_type<int>(integer_type<int>(0, 5)));
LO6RS_PROPERTY(mood, "Mood",
               enum_type<Mood>({{Mood::calm, {"calm", "Calm"}},
                                {Mood::alert, {"alert", "Alert"}}}));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(Weapon, "Weapon")
LO6RS_PROPERTY(owner, "Owner", object_pointer_type<Actor>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(Sword, "Sword")
LO6RS_END_CLASS()
int main() {
    try {
        CHECK(class_registry().size() == 7);
        CHECK(std::any_of(class_registry().begin(), class_registry().end(), [](auto p) {
            return p->name().m_programmatic == "lo6rs::CUnknownObject";
        }));
        Actor a;
        Sword w;
        a.weapon = &w;
        w.owner = &a;
        auto& p = a.classInfo().property("weapon");
        CHECK(p.type().kind() == TypeKind::POINTER);
        CHECK(p.type().classAccessor() == &Weapon::staticClassInfo);
        CHECK(p.type().referencedClass()->isA(Weapon::staticClassInfo()));
        auto& ratings = a.classInfo().property("ratings");
        CHECK(ratings.type().kind() == TypeKind::ARRAY);
        CHECK(ratings.type().elementType()->equals(*integer_type<int>(0, 10)));
        THROWS(ratings.set(a, std::array<int, 2>{1, 11}));
        CHECK(a.ratings[1] == 4);
        CHECK((!array_type<int, 2>(integer_type<int>(0, 10))
                    ->equals(*array_type<int, 2>(integer_type<int>(0, 20)))));
        auto& bonus = a.classInfo().property("bonus");
        CHECK(bonus.type().kind() == TypeKind::OPTIONAL);
        THROWS(bonus.set(a, std::optional<int>{8}));
        CHECK(a.bonus == 3);
        auto& mood = a.classInfo().property("mood");
        CHECK(mood.type().kind() == TypeKind::ENUMERATION);
        THROWS(mood.set(a, static_cast<Mood>(2)));
        CHECK(a.mood == Mood::alert);
        for (auto pF : serialization::formats()) {
            serialization::CContext write;
            write.bind("actor", a);
            write.bind("sword", w);
            std::stringstream ss;
            serialization::write_object(ss, a, *pF, write);
            serialization::write_object(ss, w, *pF, write);
            Actor dst;
            Sword dw;
            dst.point = {};
            serialization::CContext read;
            read.bind("actor", dst);
            read.bind("sword", dw);
            serialization::read_object(ss, dst, *pF, read);
            serialization::read_object(ss, dw, *pF, read);
            CHECK(dst.weapon == &dw);
            CHECK(dw.owner == &dst);
            CHECK(dst.point == a.point);
            CHECK(dst.ratings == a.ratings);
            CHECK(dst.bonus == a.bonus);
            CHECK(dst.mood == a.mood);
            if (pF->id == "text")
                CHECK(ss.str().find("Alert") != std::string::npos);
            std::stringstream invalid;
            serialization::write_object(invalid, a, *pF, write);
            Actor wrong;
            serialization::CContext wrong_ctx;
            wrong_ctx.bind("sword", wrong);
            THROWS(serialization::read_object(invalid, wrong, *pF, wrong_ctx));
            CHECK(wrong.weapon == nullptr);
            std::stringstream missing;
            THROWS(serialization::write_object(missing, a, *pF, {}));
        }
        auto pCanonical = integer_type<int>(0, 10);
        CHECK(pCanonical == integer_type<int>(0, 10));
        CHECK(pCanonical != integer_type<int>(0, 20));
        auto pNested = sequence_type<std::optional<int>>(optional_type<int>(pCanonical));
        CHECK(pNested ==
              sequence_type<std::optional<int>>(optional_type<int>(integer_type<int>(0, 10))));
        auto pPtype = native_pointer_type<int>(pCanonical);
        auto pCptype = native_pointer_type<const int>(pCanonical);
        CHECK(pPtype->kind() == TypeKind::POINTER && pPtype->elementType() == pCanonical.get());
        CHECK(!pPtype->pointeeConst() && pCptype->pointeeConst());
        CHECK(!pPtype->equals(*pCptype));
        int v = 4;
        int* pPtr = &v;
        auto pPp = native_pointer_type<int*>(pPtype, false);
        int** pPptr = &pPtr;
        CHECK(pPp->dereference(&pPptr) == &pPtr);
        CHECK(pPp->elementType() == pPtype.get());
        pPptr = nullptr;
        THROWS(pPp->validate(&pPptr));
        auto pNullable = object_pointer_type<Weapon>();
        auto pNonnull = object_pointer_type<Weapon>(false);
        CHECK(!pNullable->equals(*pNonnull));
        Weapon* pNull = nullptr;
        THROWS(pNonnull->validate(&pNull));
        std::cout << "compositional types: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
