#include <lo6rs/formats/associative.hpp>
#include <cstdlib>
#include <sstream>
using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool good) {
    if (!good)
        std::abort();
}
using Ordered = std::map<std::string, int>;
using Unordered = std::unordered_map<std::string, int>;
template <class F> void test() {
    using Codec = CCodec<Ordered, F>;
    static_assert(SerializableIn<Ordered, F>);
    CContext c;
    CCallStackDebugContext ctx;
    const Ordered values{{"z", 9}, {"a", 1}};
    Unordered unordered{{"z", 9}, {"a", 1}};
    unordered.rehash(100);
    std::ostringstream out, hash_out;
    check(Codec::writeImpl(out, values, c, ctx).hasValue());
    check(CCodec<Unordered, F>::writeImpl(hash_out, unordered, c, ctx).hasValue());
    check(out.str() == hash_out.str());
    std::istringstream in(out.str()), hash_in(hash_out.str());
    auto read = Codec::readImpl(in, c, ctx);
    auto hash_read = CCodec<Unordered, F>::readImpl(hash_in, c, ctx);
    check(read.hasValue() && read.value() == values && hash_read.hasValue() &&
          hash_read.value() == unordered);
    for (std::size_t i = 0; i < out.str().size(); ++i) {
        std::istringstream truncated(out.str().substr(0, i));
        check(Codec::readImpl(truncated, c, ctx).encounteredError());
    }
    std::ostringstream duplicate;
    const std::array<std::array<int, 2>, 2> pairs{{{1, 2}, {1, 3}}};
    check(CCodec<std::array<std::array<int, 2>, 2>, F>::writeImpl(duplicate, pairs, c, ctx)
              .hasValue());
    std::istringstream dup_in(duplicate.str());
    check(CCodec<std::map<int, int>, F>::readImpl(dup_in, c, ctx).encounteredError());
    c.limits().m_maxCollection = 1;
    std::ostringstream limited;
    check(Codec::writeImpl(limited, values, c, ctx).encounteredError() && limited.str().empty());
    std::istringstream limited_in(out.str());
    check(Codec::readImpl(limited_in, c, ctx).encounteredError());
    using PMR = std::pmr::map<int, int>;
    CContext unlimited;
    std::ostringstream pmr_out;
    check(CCodec<PMR, F>::writeImpl(pmr_out, PMR{{1, 2}}, unlimited, ctx).hasValue());
    std::istringstream pmr_in(pmr_out.str());
    auto pmr = CCodec<PMR, F>::readImpl(pmr_in, unlimited, ctx);
    check(pmr.hasValue() && pmr.value().at(1) == 2 &&
          pmr.value().get_allocator().resource() == memory::resource());
}
} // namespace
int main() {
    test<CText>();
    test<CLegacyText>();
    test<CBinary>();
    test<CWire>();
}
