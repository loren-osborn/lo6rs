#include <lo6rs/lo6rs.hpp>
using namespace lo6rs;
struct Base : CObject {
#if defined(REJECT_MISSING_GENERATED_FACTORY) || defined(REJECT_MISSING_CUSTOM_FACTORY)
    virtual int action() = 0;
#endif
#if defined(REJECT_MISSING_CUSTOM_FACTORY)
    LO6RS_DECLARE_CLASS_CUSTOM_BRIDGES(Base, CObject);
#elif defined(REJECT_NONRECOVERABLE_TARGET)
    LO6RS_DECLARE_CLASS_NO_BRIDGES(Base, CObject);
#else
    LO6RS_DECLARE_CLASS(Base, CObject);
#endif
};
LO6RS_BEGIN_CLASS(Base, "Base")
LO6RS_END_CLASS()
struct Holder : CObject {
    std::map<int, std::optional<std::shared_ptr<Base>>> values;
    LO6RS_DECLARE_CLASS(Holder, CObject);
};
LO6RS_BEGIN_CLASS(Holder, "Holder")
LO6RS_PROPERTY(values, "Values",
               map_type<int, std::optional<std::shared_ptr<Base>>>(
                   integer_type<int>(),
                   optional_type<std::shared_ptr<Base>>(shared_object_type<Base>())));
LO6RS_END_CLASS()
int main() {
#if defined(REJECT_MISSING_CUSTOM_FACTORY) || defined(REJECT_NONRECOVERABLE_TARGET)
    std::istringstream input;
    (void)serialization::read_tree_permissive<Base>(input,
                                                    serialization::format<serialization::Text>());
#endif
    return Holder::static_class_info().properties().size() != 1;
}
