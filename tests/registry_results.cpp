#include <lo6rs/formats.hpp>
#include <cstdlib>
#include <sstream>
using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool good) {
    if (!good)
        std::abort();
}
using Map = std::map<int, std::variant<int, std::string>>;
static_assert(FullySerializable<Map>);
void test_registry() {
    CContext c;
    CCallStackDebugContext ctx;
    const Map value{{1, std::string("test")}, {2, 42}};
    for (auto f : formats()) {
        std::ostringstream out;
        check(write_dispatch_impl(*f, out, value, c, ctx).hasValue());
        std::istringstream in(out.str());
        auto result = read_dispatch_impl<Map>(*f, in, c, ctx);
        check(result.hasValue() && result.value() == value);
        auto copy = *f;
        std::ostringstream rejected;
        check(write_dispatch_impl(copy, rejected, value, c, ctx).encounteredError() &&
              rejected.str().empty());
        std::istringstream copied(out.str());
        check(read_dispatch_impl<Map>(copy, copied, c, ctx).encounteredError() &&
              copied.tellg() == 0);
        std::istringstream empty;
        check(read_dispatch_impl<Map>(*f, empty, c, ctx).encounteredError());
    }
}
template <class F> void test_table() {
    CContext c;
    c.limits().m_maxCollection = 1; // Envelope count codec does not apply property limits.
    CCallStackDebugContext ctx;
    const auto& f = format<F>();
    std::ostringstream out;
    check(serialization::detail::table_count_write_impl(out, f, 128, c, ctx).hasValue());
    if constexpr (std::same_as<F, CBinary>)
        check(out.str() == std::string("\x80\0\0\0", 4));
    if constexpr (std::same_as<F, CWire>)
        check(out.str() == std::string("\x80\x01", 2));
#if LO6RS_HAS_EXCEPTIONS
    std::ostringstream legacy;
    f.m_pSequenceBeginWrite(legacy, 128);
    check(out.str() == legacy.str());
#endif
    std::istringstream in(out.str());
    auto count = serialization::detail::table_count_read_impl(in, f, c, ctx);
    check(count.hasValue());
    if constexpr (!std::same_as<F, CText>)
        check(count.value() == 128);
    else
        check(count.value() == 0);
    std::istringstream empty;
    check(serialization::detail::table_count_read_impl(empty, f, c, ctx).encounteredError());
}
} // namespace
int main() {
    test_registry();
    test_table<CBinary>();
    test_table<CWire>();
    test_table<CText>();
    test_table<CLegacyText>();
}
