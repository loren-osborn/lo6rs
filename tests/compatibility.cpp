#include <lo6rs/serialization.hpp>
#include <sstream>
#include <iostream>
using namespace lo6rs;
#define LO6RS_TEST_CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define LO6RS_TEST_THROWS(...)                                                                                \
    do {                                                                                           \
        bool caught_bool = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                         \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                                             \
    } while (false)
struct CPosition : CObject {
    int m_x = 1, m_y = 2;
    LO6RS_DECLARE_CLASS(CPosition, CObject);
};
struct CCharacter : CObject {
    float m_health = 75.0f;
    int m_max = 100;
    CPosition m_pos;
    LO6RS_DECLARE_CLASS(CCharacter, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CPosition, "Position", "Position")
LO6RS_PROPERTY_NAMED(m_x, "x", "X", integer_type<int>(0, 100));
LO6RS_PROPERTY_NAMED(m_y, "y", "Y", integer_type<int>());
LO6RS_PROFILE("old", "Old Position", {{"y", "Old Y"}, {"x", "Old X"}});
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CCharacter, "Character", "Character")
LO6RS_PROPERTY_NAMED(m_health, "health", "Health", float_type<float>(0, 100));
LO6RS_PROPERTY_NAMED(m_max, "max", "Maximum", integer_type<int>(1, 100));
LO6RS_PROPERTY_NAMED(m_pos, "pos", "Location", object_type<CPosition>());
LO6RS_PROFILE("invalid", "Invalid Setter",
              {CSerializedField::adapt<CCharacter, int>(
                  "Invalid", integer_type<int>(), [](const CCharacter& c) { return c.m_max; },
                  [](CCharacter& c, int) { c.m_max = 0; })});
LO6RS_PROFILE("old", "Old Character",
              {CSerializedField::adapt<CCharacter, int>(
                   "Hit Points", integer_type<int>(0, 100),
                   [](const CCharacter& c) {
                       if (std::trunc(c.m_health) != c.m_health)
                           throw serialization::CError("lossy health");
                       return static_cast<int>(c.m_health);
                   },
                   [](CCharacter& c, int v) {
                       c.m_health = static_cast<float>(v);
                       c.m_max = 100;
                   }),
               {"pos", "Location"}});
LO6RS_END_CLASS()
int main() {
    try {
        CCharacter src;
        src.m_health = 42;
        src.m_max = 90;
        src.m_pos.m_x = 3;
        src.m_pos.m_y = 4;
        serialization::CContext old;
        old.select(src.classInfo(), "old");
        old.select(src.m_pos.classInfo(), "old");
        for (auto f_ptr : serialization::formats()) {
            std::stringstream ss;
            serialization::write_object(ss, src, *f_ptr, old);
            CCharacter dst;
            dst.m_max = 15;
            dst.m_pos.m_x = 90;
            serialization::read_object(ss, dst, *f_ptr, old);
            LO6RS_TEST_CHECK(dst.m_health == 42);
            LO6RS_TEST_CHECK(dst.m_max == 100);
            LO6RS_TEST_CHECK(dst.m_pos.m_x == 3 && dst.m_pos.m_y == 4);
            if (f_ptr->m_id == "text") {
                LO6RS_TEST_CHECK(ss.str().find("Hit Points") != std::string::npos);
                LO6RS_TEST_CHECK(ss.str().find("Old Y") < ss.str().find("Old X"));
                LO6RS_TEST_CHECK(ss.str().find("Maximum") == std::string::npos);
            }
            std::stringstream current;
            serialization::write_object(current, src, *f_ptr);
            serialization::read_object(current, dst, *f_ptr);
            LO6RS_TEST_CHECK(dst.m_max == 90);
        }
        CPosition invalid_position;
        invalid_position.m_x = 101;
        CCharacter checked;
        LO6RS_TEST_THROWS(checked.classInfo().property("pos").set(checked, invalid_position));
        LO6RS_TEST_CHECK(checked.m_pos.m_x == 1);
        CCharacter dst;
        dst.m_health = 60;
        dst.m_max = 50;
        dst.m_pos.m_x = 11;
        std::istringstream invalid(
            "{\"Health\" = 20; \"Maximum\" = 40; \"Location\" = {\"X\" = 1; \"Y\" = oops;};}");
        LO6RS_TEST_THROWS(
            serialization::read_object(invalid, dst, serialization::format<serialization::CText>()));
        LO6RS_TEST_CHECK(dst.m_health == 60 && dst.m_max == 50 && dst.m_pos.m_x == 11);
        serialization::CContext bad;
        bad.select(CCharacter::staticClassInfo(), "invalid");
        std::stringstream invalid_setter;
        serialization::write_object(invalid_setter, src,
                                    serialization::format<serialization::CText>(), bad);
        LO6RS_TEST_THROWS(serialization::read_object(invalid_setter, dst,
                                          serialization::format<serialization::CText>(), bad));
        LO6RS_TEST_CHECK(dst.m_max == 50 && dst.m_health == 60);
        src.m_health = 42.5f;
        std::stringstream ss;
        LO6RS_TEST_THROWS(serialization::write_object(ss, src, serialization::format<serialization::CText>(),
                                           old));
        std::cout << "compatibility: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
