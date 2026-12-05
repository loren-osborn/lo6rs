#include <lo6rs/scripting.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::scripting;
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
struct Point {
    int x{}, y{};
    bool operator==(const Point&) const = default;
};
namespace lo6rs::serialization {
template <class F> struct CCodec<Point, F> {
    static void write(std::ostream& out, const Point& p, const CContext& c) {
        CCodec<std::array<int, 2>, F>::write(out, {p.x, p.y}, c);
    }
    static Point read(std::istream& in, const CContext& c) {
        auto p = CCodec<std::array<int, 2>, F>::read(in, c);
        return {p[0], p[1]};
    }
};
} // namespace lo6rs::serialization
struct PointType : CNativeType<Point> {
    void validate(const void* p) const override {
        const auto& v = *static_cast<const Point*>(p);
        if (v.x < 0 || v.x > 10 || v.y < 0 || v.y > 10)
            throw std::out_of_range("point bounds");
    }
};
struct Sample : CObject {
    int health = 7;
    Point position{1, 2};
    std::vector<Point> path{{3, 4}};
    Point echo(Point p) const {
        return p;
    }
    int damage(int n) {
        return health -= n;
    }
    LO6RS_DECLARE_CLASS(Sample, CObject);
};
LO6RS_BEGIN_CLASS(Sample, "Script sample")
LO6RS_PROPERTY(health, "Health", integer_type<int>(0, 10));
LO6RS_PROPERTY(position, "Position", make_type<PointType>());
LO6RS_PROPERTY(path, "Path", sequence_type<Point>(make_type<PointType>()));
LO6RS_METHOD(echo, "Echo", make_type<PointType>(), make_type<PointType>());
LO6RS_METHOD(damage, "Damage", integer_type<int>(), integer_type<int>());
LO6RS_END_CLASS()
struct CRecord : CObject {
    int health = 7;
    LO6RS_DECLARE_CLASS(CRecord, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CRecord, "Record", "Record") LO6RS_PROPERTY(health, "Health", integer_type<int>(0, 10));
LO6RS_END_CLASS()
static Point decode(const CValue& v) {
    const auto& a = std::get<Array>(v);
    if (a.size() != 2)
        throw std::invalid_argument("expected two coordinates");
    auto integer = [](const CValue& v) {
        auto n = std::get<double>(v);
        if (!std::isfinite(n) || std::trunc(n) != n || n < -1000 || n > 1000)
            throw std::invalid_argument("invalid coordinate");
        return static_cast<int>(n);
    };
    return {integer(a[0]), integer(a[1])};
}
static CValue encode(const Point& p) {
    return Array{double(p.x), double(p.y)};
}
int main() {
    try {
        CSession s;
        Sample sample;
        auto token = s.bind(sample);
        auto ro = s.bind(std::as_const(sample));
        CHECK(token != ro && s.bind(sample) == token && s.bind(std::as_const(sample)) == ro);
        THROWS(s.get(token, "position"));
        THROWS(s.set(token, "position", Array{2.0, 3.0}));
        s.register_value_conversion<Point>(encode, decode);
        THROWS(s.register_value_conversion<Point>(encode, decode));
        THROWS(s.register_value_conversion<int>({}, [](const CValue&) { return 1; }));
        CHECK(decode(s.get(token, "position")) == Point{1, 2});
        s.set(token, "position", Array{5.0, 6.0});
        CHECK(sample.position == Point{5, 6});
        THROWS(s.set(token, "position", Array{11.0, 6.0}));
        THROWS(s.set(token, "position", Array{1.5, 6.0}));
        THROWS(s.set(token, "position", Array{1.0}));
        CHECK(sample.position == Point{5, 6});
        s.set(token, "path", Array{Array{7.0, 8.0}, Array{9.0, 10.0}});
        CHECK(sample.path == std::vector<Point>({{7, 8}, {9, 10}}));
        THROWS(s.set(token, "path", Array{Array{2.0, 3.0}, Array{0.0, 11.0}}));
        CHECK(sample.path.size() == 2 && sample.path[0] == Point{7, 8});
        CHECK(decode(s.invoke(token, "echo", {CValue(Array{2.0, 3.0})})) == Point{2, 3});
        THROWS(s.invoke(token, "echo", {CValue(Array{20.0, 3.0})}));
        CHECK(decode(s.get(ro, "position")) == Point{5, 6});
        THROWS(s.set(ro, "position", Array{0.0, 0.0}));
        THROWS(s.invoke(ro, "damage", {1.0}));
        CHECK(sample.health == 7);
        CHECK(decode(s.invoke(ro, "echo", {CValue(Array{1.0, 2.0})})) == Point{1, 2});
        CSession other;
        auto other_token = other.bind(sample);
        THROWS(other.get(other_token, "position"));
        CRecord record;
        auto r = s.bind(record);
        auto rr = s.bind(std::as_const(record));
        CHECK(s.generic_keys(r).empty());
        THROWS(s.generic_get(r, "missing"));
        THROWS(s.generic_set(r, "missing", "1"));
        THROWS(s.generic_erase(r, "missing"));
        THROWS(s.generic_add(r, "health", "3"));
        THROWS(s.generic_add(r, "Health", "3"));
        THROWS(s.generic_add(r, "", "3"));
        THROWS(s.generic_add(r, "Injected", "3; injected"));
        CHECK(!record.genericData());
        s.generic_add(r, "Future field", "[1; 2;]");
        CHECK(s.generic_keys(rr) == std::vector<std::string>{"Future field"});
        CHECK(s.generic_get(rr, "Future field") == "[1; 2;]");
        THROWS(s.generic_add(r, "Future field", "5"));
        THROWS(s.generic_set(r, "Future field", "3; injected"));
        THROWS(s.generic_set(r, "Future field", "[unterminated"));
        THROWS(s.generic_add(rr, "X", "1"));
        THROWS(s.generic_set(rr, "Future field", "0"));
        THROWS(s.generic_erase(rr, "Future field"));
        CHECK(s.generic_get(r, "Future field") == "[1; 2;]");
        s.generic_set(r, "Future field", "42");
        std::stringstream file;
        serialization::write_object(file, record, serialization::format<serialization::CText>());
        CRecord restored;
        serialization::CContext context;
        context.unknown_fields = serialization::UnknownFieldPolicy::PRESERVE;
        serialization::read_object(file, restored, serialization::format<serialization::CText>(),
                                   context);
        auto restored_token = s.bind(restored);
        CHECK(s.generic_get(restored_token, "Future field") == "42");
        s.generic_erase(r, "Future field");
        CHECK(!record.genericData());
        CHECK(s.generic_get(restored_token, "Future field") == "42");
        THROWS(CSession(&serialization::format<serialization::CBinary>()));
        auto dying = std::make_unique<CRecord>();
        auto dead = s.bind(std::as_const(*dying));
        dying.reset();
        THROWS(s.generic_keys(dead));
        THROWS(s.get(dead, "health"));
        std::cout << "scripting extensions: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
