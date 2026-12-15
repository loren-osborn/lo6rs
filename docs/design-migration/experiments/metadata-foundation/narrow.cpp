#include <lo6rs/error.hpp>
#include <lo6rs/formats/primitive_read.hpp>
#include <cstdlib>
template <class T> concept Complete = requires { sizeof(T); };
static_assert(!Complete<lo6rs::CClassInfo>);
extern "C" bool check_foundation(const lo6rs::CError&);
int main() {
    lo6rs::CError error("ordinary failure");
    if (!check_foundation(error) || &error.GetClassInfo() != &lo6rs::CError::GetStaticClassInfo())
        std::abort();
    lo6rs::serialization::CInvalidBooleanError invalid(2);
    if (&invalid.GetClassInfo() != &lo6rs::serialization::CInvalidBooleanError::GetStaticClassInfo())
        std::abort();
}
