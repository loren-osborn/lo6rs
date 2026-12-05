#include <lo6rs/tree/read.hpp>
#include <lo6rs/tree/write.hpp>

// Native tree reconstruction does not need an owning graph or its identity table.
template <class T>
concept Complete = requires { sizeof(T); };
static_assert(!Complete<lo6rs::serialization::CObjectGraph>);

namespace {
using namespace lo6rs;
struct ConsumerTree : CObject {
    int value = 7;
    std::shared_ptr<ConsumerTree> child;
    LO6RS_DECLARE_CLASS(ConsumerTree, CObject);
};
LO6RS_BEGIN_CLASS(ConsumerTree, "Consumer Tree")
LO6RS_PROPERTY(value, "Value", integer_type<int>());
LO6RS_PROPERTY(child, "Child", shared_object_type<ConsumerTree>());
LO6RS_END_CLASS()
} // namespace

bool narrow_tree_contract() {
    using namespace lo6rs::serialization;
    ConsumerTree root, other;
    root.child = std::make_shared<ConsumerTree>();
    root.child->value = 8;
    other.value = 9;
    const auto& f = format<CBinary>();
    const lo6rs::CObject* roots[] = {&root, &other};
    auto bytes = encode_tree_section(roots, f);
    std::istringstream in(bytes + "!");
    auto forest = read_tree_section_strict(in, bytes.size(), f, {}, root.classInfo());
    if (forest.size() != 2 || in.rdbuf()->sgetc() != '!')
        return false;
    const auto& copy = dynamic_cast<const ConsumerTree&>(*forest[0]);
    if (copy.value != 7 || !copy.child || copy.child->value != 8 ||
        dynamic_cast<const ConsumerTree&>(*forest[1]).value != 9)
        return false;
    const lo6rs::CObject* aliased[] = {&root, root.child.get()};
    try {
        (void)encode_tree_section(aliased, f);
        return false;
    } catch (const CError&) {
        return true;
    }
}
