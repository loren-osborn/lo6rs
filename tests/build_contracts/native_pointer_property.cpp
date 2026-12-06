#include <lo6rs/reflection.hpp>
using namespace lo6rs;
struct CBroken : CObject {
    int* m_pAddress = nullptr;
    LO6RS_DECLARE_CLASS(CBroken, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CBroken, "Broken", "Broken")
LO6RS_PROPERTY_NAMED(m_pAddress, "address", "Address",
                     native_pointer_type<int>(integer_type<int>()));
LO6RS_END_CLASS()
int main() {}
