#include <lo6rs/tree/read.hpp>
#include <lo6rs/tree/write.hpp>

// Native tree reconstruction does not need an owning graph or its identity table.
template <class T>
concept Complete = requires { sizeof(T); };
static_assert(!Complete<lo6rs::serialization::CObjectGraph>);

namespace {
using namespace lo6rs;
struct CConsumerTree : CObject {
    int m_value = 7;
    std::shared_ptr<CConsumerTree> m_pChild;
    LO6RS_DECLARE_CLASS(CConsumerTree, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CConsumerTree, "ConsumerTree", "Consumer Tree")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>());
LO6RS_PROPERTY_NAMED(m_pChild, "child", "Child", shared_object_type<CConsumerTree>());
LO6RS_END_CLASS()
} // namespace

bool narrow_tree_contract() {
    using namespace lo6rs::serialization;
    CConsumerTree root, other;
    root.m_pChild = std::make_shared<CConsumerTree>();
    root.m_pChild->m_value = 8;
    other.m_value = 9;
    const auto& f = format<CBinary>();
    const lo6rs::CObject* roots[] = {&root, &other};
    auto bytes = encode_tree_section(roots, f);
    std::istringstream in(bytes + "!");
    auto forest = read_tree_section_strict(in, bytes.size(), f, {}, root.GetClassInfo());
    if (forest.size() != 2 || in.rdbuf()->sgetc() != '!')
        return false;
    const auto& copy = dynamic_cast<const CConsumerTree&>(*forest[0]);
    if (copy.m_value != 7 || !copy.m_pChild || copy.m_pChild->m_value != 8 ||
        dynamic_cast<const CConsumerTree&>(*forest[1]).m_value != 9)
        return false;
    const lo6rs::CObject* aliased[] = {&root, root.m_pChild.get()};
    try {
        (void)encode_tree_section(aliased, f);
        return false;
    } catch (const CLegacyException&) {
        return true;
    }
}
