#include <lo6rs/maps.hpp>
#include <lo6rs/lo6rs.hpp>
#include <sstream>
#include <stdexcept>
using namespace lo6rs;
struct CMapHolder : CObject {
    CMap<int, int> m_scores{integer_type<int>(1, 9), integer_type<int>(0, 10), {{1, 4}, {3, 5}}};
    LO6RS_DECLARE_CLASS(CMapHolder, CObject);
};
LO6RS_BEGIN_CLASS(CMapHolder, "Map holder")
LO6RS_PROPERTY(m_scores, "Scores", map_value_type(integer_type<int>(1, 9), integer_type<int>(0, 10)));
LO6RS_END_CLASS()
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
void reflected_map() {
    using namespace serialization;
    auto key_ptr = integer_type<int>(1, 9);
    auto mapped_ptr = integer_type<int>(0, 10);
    auto descriptor_ptr = map_value_type(key_ptr, mapped_ptr);
    auto native_ptr = map_type<int, int, std::less<int>, CMap<int, int>::NativeStorage::allocator_type>(key_ptr, mapped_ptr);
    CMapHolder source;
    source.m_scores.set(2, 8);
    check(descriptor_ptr->kind() == TypeKind::ASSOCIATIVE && descriptor_ptr->orderedKeys());
    check(descriptor_ptr->keyType()->equals(*key_ptr) && descriptor_ptr->mappedType()->equals(*mapped_ptr));
    auto entries = descriptor_ptr->entries(source.m_scores);
    check(memory::any_cast<CMap<int, int>>(descriptor_ptr->composeEntries(entries)).values() == source.m_scores.values());
    entries.push_back(entries.front());
    reject([&] { (void)descriptor_ptr->composeEntries(entries); });
    for (auto format_ptr : formats()) {
        std::stringstream bytes, native;
        descriptor_ptr->write(bytes, &source.m_scores, *format_ptr, {});
        native_ptr->write(native, &source.m_scores.values(), *format_ptr, {});
        check(bytes.str() == native.str());
        auto decoded = memory::any_cast<CMap<int, int>>(descriptor_ptr->readDefault(bytes, *format_ptr, {}));
        check(decoded.values() == source.m_scores.values());
        auto original = decoded.values();
        for (std::size_t i = 0; i < native.str().size(); ++i) {
            std::istringstream truncated(native.str().substr(0, i));
            reject([&] { descriptor_ptr->read(truncated, &decoded, *format_ptr, {}); });
            check(decoded.values() == original);
        }
        CContext limit;
        limit.m_maxCollection = 2;
        std::istringstream limited(native.str());
        reject([&] { descriptor_ptr->read(limited, &decoded, *format_ptr, limit); });
        check(decoded.values() == original);
        std::stringstream object_bytes;
        write_object(object_bytes, source, *format_ptr);
        CMapHolder target;
        read_object(object_bytes, target, *format_ptr);
        check(target.m_scores.values() == source.m_scores.values());
    }
    CMap<int, int> different(integer_type<int>(0, 9), mapped_ptr);
    reject([&] { descriptor_ptr->validate(&different); });
    editor::CSession session;
    session.select(source);
    session.setMapEntry("m_scores", 1, 7);
    check(source.m_scores.at(1) == 7 && session.undo() && source.m_scores.at(1) == 4);
    session.renameMapKey("m_scores", 1, 9);
    check(source.m_scores.at(9) == 4 && session.undo() && source.m_scores.at(1) == 4);
    reject([&] { session.setMapEntry("m_scores", 1, 11); });
}
} // namespace
int main() { map_access(); reflected_map(); }
