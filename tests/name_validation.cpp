#include <lo6rs/lo6rs.hpp>
#include <iostream>

using namespace lo6rs;
using namespace lo6rs::resources;

#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
template <class F> void rejects(F action) {
    try {
        action();
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error("expected invalid_argument");
}
struct Tag {
    using dependencies = Dependencies<>;
};
struct Object : CObject {
    int number = 0;
    int method() const {
        return number;
    }
};
enum class Choice { one };

int main() try {
    DynamicResourceList<int, Tag> catalog({"catalog", "Catalog"});
    CList<int> ordinary({"ordinary", "Ordinary"});
    CClassInfo info({"test", "Test"}, nullptr);
    auto load = [] { return std::make_unique<int>(3); };
    for (bool human : {false, true}) {
        Name bad{"bad", "Bad"};
        (human ? bad.human : bad.programmatic).clear();
        rejects([&] { catalog.append(bad, load); });
        rejects([&] { ordinary.insert(bad, 1); });
        rejects([&] { CList<int> list(bad); });
        rejects([&] { CClassInfo cls(bad, nullptr); });
        rejects([&] { CProperty p(bad, &Object::number, integer_type<int>()); });
        rejects([&] { info.add_method(bad, &Object::method, integer_type<int>()); });
        rejects([&] { info.add_profile(bad, {}); });
        rejects([&] { info.add_profile({"profile", "Profile"}, {}, bad); });
        rejects([&] { enum_type<Choice>({{Choice::one, bad}}); });
        CHECK(catalog.size() == 0 && ordinary.size() == 0);
        CHECK(info.profiles().empty() && info.own_methods().empty());
    }
    Name valid{"valid", "Valid"};
    CHECK(catalog.append(valid, load) == 0);
    valid.programmatic.clear();
    CHECK(catalog.item_name(0).programmatic == "valid");
    CHECK(catalog.find_id("valid") == 0 && !catalog.resident(0));
    std::cout << "name validation PASS\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
