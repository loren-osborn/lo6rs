#include <lo6rs/scripting.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::scripting;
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
struct CPoint {
    int m_x{}, m_y{};
    bool operator==(const CPoint&) const = default;
};
namespace lo6rs::serialization {
template <class F> struct CCodec<CPoint, F> {
    static void write(std::ostream& out, const CPoint& p, const CContext& c) {
        CCodec<std::array<int, 2>, F>::write(out, {p.m_x, p.m_y}, c);
    }
    static CPoint read(std::istream& in, const CContext& c) {
        auto p = CCodec<std::array<int, 2>, F>::read(in, c);
        return {p[0], p[1]};
    }
};
} // namespace lo6rs::serialization
struct CPointType : CNativeTypeBase<CPoint> {
    void validate(const void* ptr) const override {
        const auto& v = *static_cast<const CPoint*>(ptr);
        if (v.m_x < 0 || v.m_x > 10 || v.m_y < 0 || v.m_y > 10)
            throw std::out_of_range("point bounds");
    }
};
struct CSample : CObject {
    int m_health = 7;
    CPoint m_position{1, 2};
    std::vector<CPoint> m_path{{3, 4}};
    CPoint echo(CPoint p) const {
        return p;
    }
    int damage(int n) {
        return m_health -= n;
    }
    LO6RS_DECLARE_CLASS(CSample, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CSample, "Sample", "Script sample")
LO6RS_PROPERTY_NAMED(m_health, "health", "Health", integer_type<int>(0, 10));
LO6RS_PROPERTY_NAMED(m_position, "position", "Position", make_type<CPointType>());
LO6RS_PROPERTY_NAMED(m_path, "path", "Path", sequence_type<CPoint>(make_type<CPointType>()));
LO6RS_METHOD(echo, "Echo", make_type<CPointType>(), make_type<CPointType>());
LO6RS_METHOD(damage, "Damage", integer_type<int>(), integer_type<int>());
LO6RS_END_CLASS()
struct CRecord : CObject {
    int m_health = 7;
    LO6RS_DECLARE_CLASS(CRecord, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CRecord, "Record", "Record")
LO6RS_PROPERTY_NAMED(m_health, "health", "Health", integer_type<int>(0, 10));
LO6RS_END_CLASS()
static CPoint decode(const CValue& v) {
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
static CValue encode(const CPoint& p) {
    return Array{double(p.m_x), double(p.m_y)};
}
int main() {
    try {
        CSession s;
        CSample sample;
        auto token = s.bind(sample);
        auto ro = s.bind(std::as_const(sample));
        LO6RS_TEST_CHECK(token != ro && s.bind(sample) == token &&
                         s.bind(std::as_const(sample)) == ro);
        LO6RS_TEST_THROWS(s.get(token, "position"));
        LO6RS_TEST_THROWS(s.set(token, "position", Array{2.0, 3.0}));
        s.registerValueConversion<CPoint>(encode, decode);
        LO6RS_TEST_THROWS(s.registerValueConversion<CPoint>(encode, decode));
        LO6RS_TEST_THROWS(s.registerValueConversion<int>({}, [](const CValue&) { return 1; }));
        LO6RS_TEST_CHECK(decode(s.get(token, "position")) == CPoint{1, 2});
        s.set(token, "position", Array{5.0, 6.0});
        LO6RS_TEST_CHECK(sample.m_position == CPoint{5, 6});
        LO6RS_TEST_THROWS(s.set(token, "position", Array{11.0, 6.0}));
        LO6RS_TEST_THROWS(s.set(token, "position", Array{1.5, 6.0}));
        LO6RS_TEST_THROWS(s.set(token, "position", Array{1.0}));
        LO6RS_TEST_CHECK(sample.m_position == CPoint{5, 6});
        s.set(token, "path", Array{Array{7.0, 8.0}, Array{9.0, 10.0}});
        LO6RS_TEST_CHECK(sample.m_path == std::vector<CPoint>({{7, 8}, {9, 10}}));
        LO6RS_TEST_THROWS(s.set(token, "path", Array{Array{2.0, 3.0}, Array{0.0, 11.0}}));
        LO6RS_TEST_CHECK(sample.m_path.size() == 2 && sample.m_path[0] == CPoint{7, 8});
        LO6RS_TEST_CHECK(decode(s.invoke(token, "echo", {CValue(Array{2.0, 3.0})})) ==
                         CPoint{2, 3});
        LO6RS_TEST_THROWS(s.invoke(token, "echo", {CValue(Array{20.0, 3.0})}));
        LO6RS_TEST_CHECK(decode(s.get(ro, "position")) == CPoint{5, 6});
        LO6RS_TEST_THROWS(s.set(ro, "position", Array{0.0, 0.0}));
        LO6RS_TEST_THROWS(s.invoke(ro, "damage", {1.0}));
        LO6RS_TEST_CHECK(sample.m_health == 7);
        LO6RS_TEST_CHECK(decode(s.invoke(ro, "echo", {CValue(Array{1.0, 2.0})})) == CPoint{1, 2});
        CSession other;
        auto other_token = other.bind(sample);
        LO6RS_TEST_THROWS(other.get(other_token, "position"));
        CRecord record;
        auto r = s.bind(record);
        auto rr = s.bind(std::as_const(record));
        LO6RS_TEST_CHECK(s.genericKeys(r).empty());
        LO6RS_TEST_THROWS(s.genericGet(r, "missing"));
        LO6RS_TEST_THROWS(s.genericSet(r, "missing", "1"));
        LO6RS_TEST_THROWS(s.genericErase(r, "missing"));
        LO6RS_TEST_THROWS(s.genericAdd(r, "health", "3"));
        LO6RS_TEST_THROWS(s.genericAdd(r, "Health", "3"));
        LO6RS_TEST_THROWS(s.genericAdd(r, "", "3"));
        LO6RS_TEST_THROWS(s.genericAdd(r, "Injected", "3; injected"));
        LO6RS_TEST_CHECK(!record.genericData());
        s.genericAdd(r, "Future field", "[1; 2;]");
        LO6RS_TEST_CHECK(s.genericKeys(rr) == std::vector<std::string>{"Future field"});
        LO6RS_TEST_CHECK(s.genericGet(rr, "Future field") == "[1; 2;]");
        LO6RS_TEST_THROWS(s.genericAdd(r, "Future field", "5"));
        LO6RS_TEST_THROWS(s.genericSet(r, "Future field", "3; injected"));
        LO6RS_TEST_THROWS(s.genericSet(r, "Future field", "[unterminated"));
        LO6RS_TEST_THROWS(s.genericAdd(rr, "X", "1"));
        LO6RS_TEST_THROWS(s.genericSet(rr, "Future field", "0"));
        LO6RS_TEST_THROWS(s.genericErase(rr, "Future field"));
        LO6RS_TEST_CHECK(s.genericGet(r, "Future field") == "[1; 2;]");
        s.genericSet(r, "Future field", "42");
        std::stringstream file;
        serialization::write_object(file, record, serialization::format<serialization::CText>());
        CRecord restored;
        serialization::CContext context;
        context.policy().m_unknownFields = serialization::UnknownFieldPolicy::PRESERVE;
        serialization::read_object(file, restored, serialization::format<serialization::CText>(),
                                   context);
        auto restored_token = s.bind(restored);
        LO6RS_TEST_CHECK(s.genericGet(restored_token, "Future field") == "42");
        s.genericErase(r, "Future field");
        LO6RS_TEST_CHECK(!record.genericData());
        LO6RS_TEST_CHECK(s.genericGet(restored_token, "Future field") == "42");
        LO6RS_TEST_THROWS(CSession(&serialization::format<serialization::CBinary>()));
        auto dying_ptr = std::make_unique<CRecord>();
        auto dead = s.bind(std::as_const(*dying_ptr));
        dying_ptr.reset();
        LO6RS_TEST_THROWS(s.genericKeys(dead));
        LO6RS_TEST_THROWS(s.get(dead, "health"));
        std::cout << "scripting extensions: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
