#include <lo6rs/maps.hpp>
#include <lo6rs/reflection.hpp>
#include <stdexcept>
using namespace lo6rs;
namespace {
void check(bool condition) {
    if (!condition)
        throw std::runtime_error("virtual map check failed");
}
template <class Action> void reject(Action action) {
    try {
        action();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error("invalid map operation accepted");
}
void map_access() {
    auto key_ptr = integer_type<int>(1, 9);
    auto mapped_ptr = integer_type<int>(0, 10);
    CMap<int, int> map(key_ptr, mapped_ptr, {{3, 5}, {1, 5}});
    CVirtualMap& view = map;
    check(view.size() == 2 && view.orderedKeys() && view.editable());
    check(view.keyType().equals(*key_ptr) && view.mappedType().equals(*mapped_ptr));
    auto entries = view.entries();
    check(entries.size() == 2 && memory::any_cast<int>(entries.front().first) == 1);
    check(view.contains(3) && !view.contains(2));
    check(memory::any_cast<int>(view.copyMapped(3)) == 5);
    view.set(3, 6);
    view.set(2, 4);
    check(map.at(3) == 6 && map.at(2) == 4 && map.size() == 3);
    reject([&] { view.set(0, 1); });
    reject([&] { view.set(3, 11); });
    reject([&] { view.set(std::string("3"), 1); });
    reject([&] { view.rename(3, 2); });
    reject([&] { view.rename(9, 8); });
    reject([&] { view.erase(9); });
    reject([&] { (void)view.copyMapped(9); });
    check(map.size() == 3 && map.at(3) == 6);
    view.rename(3, 3);
    view.rename(3, 8);
    check(!view.contains(3) && map.at(8) == 6);
    view.erase(2);
    check(map.size() == 2 && !view.contains(2));
    auto copy = map;
    copy.set(8, 7);
    check(map.at(8) == 6 && copy.at(8) == 7);
    reject([&] { CMap<int, int> invalid(key_ptr, mapped_ptr, {{0, 1}}); });
    reject([&] { CMap<int, int> invalid({}, mapped_ptr); });
}
} // namespace
int main() { map_access(); }
