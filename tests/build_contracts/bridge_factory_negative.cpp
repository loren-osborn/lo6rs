#include <lo6rs/reflection.hpp>
#if defined(REJECT_MISSING_CUSTOM_FACTORY) || defined(REJECT_NONRECOVERABLE_TARGET)
#include <lo6rs/tree/read.hpp>
#endif
using namespace lo6rs;
struct CBase : CObject {
#if defined(REJECT_MISSING_GENERATED_FACTORY) || defined(REJECT_MISSING_CUSTOM_FACTORY)
    virtual int action() = 0;
#endif
#if defined(REJECT_MISSING_CUSTOM_FACTORY)
    LO6RS_DECLARE_CLASS_CUSTOM_BRIDGES(CBase, CObject);
#elif defined(REJECT_NONRECOVERABLE_TARGET)
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CBase, CObject);
#else
    LO6RS_DECLARE_CLASS(CBase, CObject);
#endif
};
LO6RS_BEGIN_CLASS_NAMED(CBase, "Base", "Base")
LO6RS_END_CLASS()
struct CHolder : CObject {
    std::map<int, std::optional<std::shared_ptr<CBase>>> m_values;
    LO6RS_DECLARE_CLASS(CHolder, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CHolder, "Holder", "Holder")
LO6RS_PROPERTY_NAMED(m_values, "values", "Values",
                     map_type<int, std::optional<std::shared_ptr<CBase>>>(
                         integer_type<int>(),
                         optional_type<std::shared_ptr<CBase>>(shared_object_type<CBase>())));
LO6RS_END_CLASS()
int main() {
#if defined(REJECT_MISSING_CUSTOM_FACTORY) || defined(REJECT_NONRECOVERABLE_TARGET)
    std::istringstream input;
    (void)serialization::read_tree_permissive<CBase>(input,
                                                     serialization::format<serialization::CText>());
#endif
    return CHolder::GetStaticClassInfo().properties().size() != 1;
}
