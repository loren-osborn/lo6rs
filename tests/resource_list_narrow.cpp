#include <lo6rs/lists/item_type.hpp>
#include <lo6rs/resources/basic_list.hpp>
#include <lo6rs/resources/index_codec.hpp>
#include <iostream>

// No application metadata provider: native class publication is unnecessary.
namespace {
using namespace lo6rs;
using namespace lo6rs::resources;
struct CTag {
    using Dependencies = CDependencies<>;
};
using Catalog = DynamicResourceList<int, CTag>;
Catalog& catalog() {
    static Catalog list({"narrow", "Narrow"});
    return list;
}
using Ref = CResourceIndex<catalog, true>;
CList<int>& ordinary() {
    static CList<int> list({"ordinary", "Ordinary"});
    return list;
}
void check(bool condition_bool) {
    if (!condition_bool)
        throw std::runtime_error("narrow resource/list contract failed");
}
template <class F> void reject(F action) {
    try {
        action();
    } catch (const std::out_of_range&) {
        return;
    }
    throw std::runtime_error("invalid list identity accepted");
}
} // namespace
int main() try {
    auto& values = ordinary();
    auto one = values.insert({"one", "One"}, 1);
    auto two = values.insert({"two", "Two"}, 2);
    values.erase(one);
    reject([&] { (void)values.find("one"); });
    check(values.findId("Two", true) == two.value());
    auto descriptor_ptr = list_item_type(&ordinary, false);
    serialization::CContext context;
    for (auto f_ptr : serialization::formats()) {
        std::stringstream bytes;
        descriptor_ptr->write(bytes, &two, *f_ptr, context);
        decltype(two) decoded;
        descriptor_ptr->read(bytes, &decoded, *f_ptr, context);
        check(decoded == two);
    }
    auto& assets = catalog();
    int loads = 0;
    auto load = [&] {
        ++loads;
        return std::make_unique<int>(7);
    };
    auto id = assets.appendNamed("asset", load);
    {
        Ref ref(id);
        std::stringstream bytes;
        serialization::CCodec<Ref, serialization::CText>::write(bytes, ref, context);
        auto decoded = serialization::CCodec<Ref, serialization::CText>::read(bytes, context);
        check(decoded.index() == id && assets.count(id) == 2 && loads == 0);
        auto borrow = ref.borrow();
        check(*borrow == 7 && loads == 1 && assets.purge() == 0);
    }
    check(assets.purge() == 1 && assets.count(id) == 0);
    assets.erase(id);
    reject([&] { (void)assets.findCanonicalId("asset"); });
    check(assets.appendNamed("asset", load) == id && !assets.resident(id));
    std::cout << "narrow resource/list contract PASS\n";
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
