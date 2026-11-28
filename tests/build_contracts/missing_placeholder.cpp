#include <lo6rs/tree.hpp>
using namespace lo6rs;
struct Base : CObject {
    LO6RS_DECLARE_CLASS(Base, CObject);
};
struct Holder : CObject {
    std::shared_ptr<Base> value;
    LO6RS_DECLARE_CLASS(Holder, CObject);
};
LO6RS_BEGIN_CLASS(Base, "Base")
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(Holder, "Holder") LO6RS_PROPERTY(value, "Value", shared_object_type<Base>());
LO6RS_END_CLASS()
int main() {
    std::istringstream input;
    (void)serialization::read_tree_permissive<Base>(input, serialization::format<serialization::Text>());
}
