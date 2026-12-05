#include <lo6rs/serialization.hpp>
#include <sstream>
#include <iostream>
using namespace lo6rs;
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define THROWS(...)                                                                                \
    do {                                                                                           \
        bool caught = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught = true;                                                                         \
        }                                                                                          \
        CHECK(caught);                                                                             \
    } while (false)
struct CPosition : CObject {
    int x = 1, y = 2;
    LO6RS_DECLARE_CLASS(CPosition, CObject);
};
struct CCharacter : CObject {
    float health = 75.0f;
    int max = 100;
    CPosition pos;
    LO6RS_DECLARE_CLASS(CCharacter, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CPosition, "Position", "Position")
LO6RS_PROPERTY(x, "X", integer_type<int>(0, 100));
LO6RS_PROPERTY(y, "Y", integer_type<int>());
LO6RS_PROFILE("old", "Old Position", {{"y", "Old Y"}, {"x", "Old X"}});
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CCharacter, "Character", "Character")
LO6RS_PROPERTY(health, "Health", float_type<float>(0, 100));
LO6RS_PROPERTY(max, "Maximum", integer_type<int>(1, 100));
LO6RS_PROPERTY(pos, "Location", object_type<CPosition>());
LO6RS_PROFILE("invalid", "Invalid Setter",
              {CSerializedField::adapt<CCharacter, int>(
                  "Invalid", integer_type<int>(), [](const CCharacter& c) { return c.max; },
                  [](CCharacter& c, int) { c.max = 0; })});
LO6RS_PROFILE("old", "Old Character",
              {CSerializedField::adapt<CCharacter, int>(
                   "Hit Points", integer_type<int>(0, 100),
                   [](const CCharacter& c) {
                       if (std::trunc(c.health) != c.health)
                           throw serialization::CError("lossy health");
                       return static_cast<int>(c.health);
                   },
                   [](CCharacter& c, int v) {
                       c.health = static_cast<float>(v);
                       c.max = 100;
                   }),
               {"pos", "Location"}});
LO6RS_END_CLASS()
int main() {
    try {
        CCharacter src;
        src.health = 42;
        src.max = 90;
        src.pos.x = 3;
        src.pos.y = 4;
        serialization::CContext old;
        old.select(src.classInfo(), "old");
        old.select(src.pos.classInfo(), "old");
        for (auto f : serialization::formats()) {
            std::stringstream ss;
            serialization::write_object(ss, src, *f, old);
            CCharacter dst;
            dst.max = 15;
            dst.pos.x = 90;
            serialization::read_object(ss, dst, *f, old);
            CHECK(dst.health == 42);
            CHECK(dst.max == 100);
            CHECK(dst.pos.x == 3 && dst.pos.y == 4);
            if (f->m_id == "text") {
                CHECK(ss.str().find("Hit Points") != std::string::npos);
                CHECK(ss.str().find("Old Y") < ss.str().find("Old X"));
                CHECK(ss.str().find("Maximum") == std::string::npos);
            }
            std::stringstream current;
            serialization::write_object(current, src, *f);
            serialization::read_object(current, dst, *f);
            CHECK(dst.max == 90);
        }
        CPosition invalid_position;
        invalid_position.x = 101;
        CCharacter checked;
        THROWS(checked.classInfo().property("pos").set(checked, invalid_position));
        CHECK(checked.pos.x == 1);
        CCharacter dst;
        dst.health = 60;
        dst.max = 50;
        dst.pos.x = 11;
        std::istringstream invalid(
            "{\"Health\" = 20; \"Maximum\" = 40; \"Location\" = {\"X\" = 1; \"Y\" = oops;};}");
        THROWS(
            serialization::read_object(invalid, dst, serialization::format<serialization::CText>()));
        CHECK(dst.health == 60 && dst.max == 50 && dst.pos.x == 11);
        serialization::CContext bad;
        bad.select(CCharacter::staticClassInfo(), "invalid");
        std::stringstream invalid_setter;
        serialization::write_object(invalid_setter, src,
                                    serialization::format<serialization::CText>(), bad);
        THROWS(serialization::read_object(invalid_setter, dst,
                                          serialization::format<serialization::CText>(), bad));
        CHECK(dst.max == 50 && dst.health == 60);
        src.health = 42.5f;
        std::stringstream ss;
        THROWS(serialization::write_object(ss, src, serialization::format<serialization::CText>(),
                                           old));
        std::cout << "compatibility: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
