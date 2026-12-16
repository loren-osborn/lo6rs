#include <lo6rs/formats/collection_codecs.hpp>
#include <cstdlib>
#include <sstream>
using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool good) {
    if (!good)
        std::abort();
}
using Choice = std::variant<int, std::string, int>;
template <class F> void test() {
    using Codec = CCodec<Choice, F>;
    static_assert(SerializableIn<Choice, F>);
    CContext c;
    CCallStackDebugContext ctx;
    for (const Choice& value :
         {Choice(std::in_place_index<0>, 37), Choice(std::in_place_index<1>, "hello"),
          Choice(std::in_place_index<2>, 37)}) {
        std::ostringstream out;
        check(Codec::writeImpl(out, value, c, ctx).hasValue());
        std::istringstream in(out.str());
        auto read = Codec::readImpl(in, c, ctx);
        check(read.hasValue() && read.value() == value);
        // Every proper prefix must be rejected, including missing payload and closing frame.
        for (std::size_t i = 0; i < out.str().size(); ++i) {
            std::istringstream truncated(out.str().substr(0, i));
            check(Codec::readImpl(truncated, c, ctx).encounteredError());
        }
    }
    // Generate the same framing with an out-of-range index using the native array codec.
    std::ostringstream invalid;
    check(CCodec<std::array<std::uint32_t, 2>, F>::writeImpl(invalid, {3, 42}, c, ctx).hasValue());
    std::istringstream wrong(invalid.str());
    check(Codec::readImpl(wrong, c, ctx).encounteredError());
    c.limits().m_maxCollection = 1;
    std::ostringstream limited;
    check(Codec::writeImpl(limited, Choice(std::in_place_index<0>, 5), c, ctx).encounteredError() &&
          limited.str().empty());
    std::istringstream limited_in(invalid.str());
    check(Codec::readImpl(limited_in, c, ctx).encounteredError());
}
} // namespace
int main() {
    test<CText>();
    test<CLegacyText>();
    test<CBinary>();
    test<CWire>();
}
