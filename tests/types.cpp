#include <lo6rs/serialization.hpp>
#include <iostream>
#include <sstream>
#include <stdexcept>
using namespace lo6rs;
#define LO6RS_TEST_CHECK(x)                                                                        \
    do {                                                                                           \
        if (!(x))                                                                                  \
            throw std::runtime_error(#x);                                                          \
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
struct CPoint {
    int m_x{}, m_y{};
    bool operator==(const CPoint&) const = default;
};
namespace lo6rs::serialization {
template <class F> struct CCodec<CPoint, F> {
    static void write(std::ostream& s, const CPoint& p, const CContext& c) {
        F::beginWrite(s);
        F::fieldWrite(s, "X");
        CCodec<int, F>::write(s, p.m_x, c);
        F::fieldEndWrite(s);
        F::fieldWrite(s, "Y");
        CCodec<int, F>::write(s, p.m_y, c);
        F::fieldEndWrite(s);
        F::endWrite(s);
    }
    static CPoint read(std::istream& s, const CContext& c) {
        F::beginRead(s);
        F::fieldRead(s, "X");
        auto x = CCodec<int, F>::read(s, c);
        F::fieldEndRead(s);
        F::fieldRead(s, "Y");
        auto y = CCodec<int, F>::read(s, c);
        F::fieldEndRead(s);
        F::endRead(s);
        return {x, y};
    }
};
} // namespace lo6rs::serialization
enum class Mood : int { CALM = 1, ALERT = 4 };
struct CWeapon;
struct CActor : CObject {
    CWeapon* m_pWeapon = nullptr;
    CPoint m_point{2, 3};
    std::array<int, 2> m_ratings{3, 4};
    std::optional<int> m_bonus{3};
    Mood m_mood = Mood::ALERT;
    LO6RS_DECLARE_CLASS(CActor, CObject);
};
struct CWeapon : CObject {
    CActor* m_pOwner = nullptr;
    LO6RS_DECLARE_CLASS(CWeapon, CObject);
};
struct CSword : CWeapon {
    LO6RS_DECLARE_CLASS(CSword, CWeapon);
};
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CActor, CUnknownActor, "UnknownActor", "Unknown Actor")
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CWeapon, CUnknownWeapon, "UnknownWeapon", "Unknown Weapon")
LO6RS_BEGIN_CLASS_NAMED(CActor, "Actor", "Actor")
LO6RS_PROPERTY_NAMED(m_pWeapon, "weapon", "Weapon", object_pointer_type<CWeapon>());
LO6RS_PROPERTY_NAMED(m_point, "point", "Location", value_type<CPoint>());
LO6RS_PROPERTY_NAMED(m_ratings, "ratings", "Ratings", array_type<int, 2>(integer_type<int>(0, 10)));
LO6RS_PROPERTY_NAMED(m_bonus, "bonus", "Bonus", optional_type<int>(integer_type<int>(0, 5)));
LO6RS_PROPERTY_NAMED(m_mood, "mood", "Mood",
                     enum_type<Mood>({{Mood::CALM, {"calm", "Calm"}},
                                      {Mood::ALERT, {"alert", "Alert"}}}));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CWeapon, "Weapon", "Weapon")
LO6RS_PROPERTY_NAMED(m_pOwner, "owner", "Owner", object_pointer_type<CActor>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CSword, "Sword", "Sword")
LO6RS_END_CLASS()
int main() {
    try {
        LO6RS_TEST_CHECK(class_registry().size() == 7);
        LO6RS_TEST_CHECK(std::any_of(class_registry().begin(), class_registry().end(), [](auto p) {
            return p->name().m_programmatic == "lo6rs::CUnknownObject";
        }));
        CActor a;
        CSword w;
        a.m_pWeapon = &w;
        w.m_pOwner = &a;
        auto& p = a.GetClassInfo().property("weapon");
        LO6RS_TEST_CHECK(p.type().kind() == TypeKind::POINTER);
        LO6RS_TEST_CHECK(p.type().classAccessor() == &CWeapon::GetStaticClassInfo);
        LO6RS_TEST_CHECK(p.type().referencedClass()->isA(CWeapon::GetStaticClassInfo()));
        auto& ratings = a.GetClassInfo().property("ratings");
        LO6RS_TEST_CHECK(ratings.type().kind() == TypeKind::ARRAY);
        LO6RS_TEST_CHECK(ratings.type().elementType()->equals(*integer_type<int>(0, 10)));
        LO6RS_TEST_THROWS(ratings.set(a, std::array<int, 2>{1, 11}));
        LO6RS_TEST_CHECK(a.m_ratings[1] == 4);
        LO6RS_TEST_CHECK((!array_type<int, 2>(integer_type<int>(0, 10))
                               ->equals(*array_type<int, 2>(integer_type<int>(0, 20)))));
        auto& bonus = a.GetClassInfo().property("bonus");
        LO6RS_TEST_CHECK(bonus.type().kind() == TypeKind::OPTIONAL);
        LO6RS_TEST_THROWS(bonus.set(a, std::optional<int>{8}));
        LO6RS_TEST_CHECK(a.m_bonus == 3);
        auto& mood = a.GetClassInfo().property("mood");
        LO6RS_TEST_CHECK(mood.type().kind() == TypeKind::ENUMERATION);
        LO6RS_TEST_THROWS(mood.set(a, static_cast<Mood>(2)));
        LO6RS_TEST_CHECK(a.m_mood == Mood::ALERT);
        for (auto f_ptr : serialization::formats()) {
            serialization::CContext write;
            write.bind("actor", a);
            write.bind("sword", w);
            std::stringstream ss;
            serialization::write_object(ss, a, *f_ptr, write);
            serialization::write_object(ss, w, *f_ptr, write);
            CActor dst;
            CSword dw;
            dst.m_point = {};
            serialization::CContext read;
            read.bind("actor", dst);
            read.bind("sword", dw);
            serialization::read_object(ss, dst, *f_ptr, read);
            serialization::read_object(ss, dw, *f_ptr, read);
            LO6RS_TEST_CHECK(dst.m_pWeapon == &dw);
            LO6RS_TEST_CHECK(dw.m_pOwner == &dst);
            LO6RS_TEST_CHECK(dst.m_point == a.m_point);
            LO6RS_TEST_CHECK(dst.m_ratings == a.m_ratings);
            LO6RS_TEST_CHECK(dst.m_bonus == a.m_bonus);
            LO6RS_TEST_CHECK(dst.m_mood == a.m_mood);
            if (f_ptr->m_id == "text")
                LO6RS_TEST_CHECK(ss.str().find("Alert") != std::string::npos);
            std::stringstream invalid;
            serialization::write_object(invalid, a, *f_ptr, write);
            CActor wrong;
            serialization::CContext wrong_ctx;
            wrong_ctx.bind("sword", wrong);
            LO6RS_TEST_THROWS(serialization::read_object(invalid, wrong, *f_ptr, wrong_ctx));
            LO6RS_TEST_CHECK(wrong.m_pWeapon == nullptr);
            std::stringstream missing;
            LO6RS_TEST_THROWS(serialization::write_object(missing, a, *f_ptr, {}));
        }
        auto canonical_ptr = integer_type<int>(0, 10);
        LO6RS_TEST_CHECK(canonical_ptr == integer_type<int>(0, 10));
        LO6RS_TEST_CHECK(canonical_ptr != integer_type<int>(0, 20));
        auto nested_ptr = sequence_type<std::optional<int>>(optional_type<int>(canonical_ptr));
        LO6RS_TEST_CHECK(nested_ptr == sequence_type<std::optional<int>>(
                                           optional_type<int>(integer_type<int>(0, 10))));
        auto ptype_ptr = native_pointer_type<int>(canonical_ptr);
        auto cptype_ptr = native_pointer_type<const int>(canonical_ptr);
        LO6RS_TEST_CHECK(ptype_ptr->kind() == TypeKind::POINTER &&
                         ptype_ptr->elementType() == canonical_ptr.get());
        LO6RS_TEST_CHECK(!ptype_ptr->pointeeConst() && cptype_ptr->pointeeConst());
        LO6RS_TEST_CHECK(!ptype_ptr->equals(*cptype_ptr));
        int v = 4;
        int* ptr = &v;
        auto pp_ptr = native_pointer_type<int*>(ptype_ptr, false);
        int** pptr_ptr = &ptr;
        LO6RS_TEST_CHECK(pp_ptr->dereference(&pptr_ptr) == &ptr);
        LO6RS_TEST_CHECK(pp_ptr->elementType() == ptype_ptr.get());
        pptr_ptr = nullptr;
        LO6RS_TEST_THROWS(pp_ptr->validate(&pptr_ptr));
        auto nullable_ptr = object_pointer_type<CWeapon>();
        auto nonnull_ptr = object_pointer_type<CWeapon>(false);
        LO6RS_TEST_CHECK(!nullable_ptr->equals(*nonnull_ptr));
        CWeapon* null_ptr = nullptr;
        LO6RS_TEST_THROWS(nonnull_ptr->validate(&null_ptr));
        std::cout << "compositional types: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
