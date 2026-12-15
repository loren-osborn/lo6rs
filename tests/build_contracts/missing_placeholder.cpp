#include <lo6rs/reflection/macros.hpp>
#include <lo6rs/reflection/object_references.hpp>
using namespace lo6rs;
struct CBase : CObject {
    LO6RS_DECLARE_CLASS(CBase, CObject);
};
struct CHolder : CObject {
    std::shared_ptr<CBase> m_pValue;
    LO6RS_DECLARE_CLASS(CHolder, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CBase, "Base", "Base")
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CHolder, "Holder", "Holder")
LO6RS_PROPERTY_NAMED(m_pValue, "value", "Value", shared_object_type<CBase>());
LO6RS_END_CLASS()
int main() {
    auto placeholder_ptr = CBase::lo6rsMakeUnknown();
    return CHolder::GetStaticClassInfo().properties().size() != 1 ||
           !dynamic_cast<CBase*>(placeholder_ptr.get());
}
