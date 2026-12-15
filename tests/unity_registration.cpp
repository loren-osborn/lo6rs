#include <lo6rs/reflection/macros.hpp>
#include <lo6rs/reflection/scalar_types.hpp>
#include <stdexcept>

using namespace lo6rs;
using namespace lo6rs::serialization;

// Simulate a unity build: independently authored source fragments have the
// public registration, anchor and unknown-factory macros at identical lines.
#include "unity_registration/a.inc"
#include "unity_registration/b.inc"

int main() {
    const auto& a = CUnityA::GetStaticClassInfo();
    const auto& b = CUnityB::GetStaticClassInfo();
    if (&a == &b || a.name().m_programmatic != "CUnityA" || b.name().m_programmatic != "CUnityB")
        throw std::runtime_error("unity class identities differ from declarations");
    CUnityA first;
    CUnityB second;
    a.property("m_value").set(first, 12);
    b.property("m_value").set(second, 34);
    if (first.m_value != 12 || second.m_value != 34)
        throw std::runtime_error("unity property registration failed");
    const auto first_unknown_ptr = CUnityA::lo6rsMakeUnknown();
    const auto second_unknown_ptr = CUnityB::lo6rsMakeUnknown();
    if (!first_unknown_ptr || !second_unknown_ptr ||
        &first_unknown_ptr->GetClassInfo() != &CUnityUnknownA::GetStaticClassInfo() ||
        &second_unknown_ptr->GetClassInfo() != &CUnityUnknownB::GetStaticClassInfo())
        throw std::runtime_error("unity unknown factory registration failed");
}
