#include "registered.hpp"
#include <lo6rs/serialization/object_read.hpp>
#include <lo6rs/serialization/object_write.hpp>
#include <sstream>
#include <iostream>
// The only reference to this otherwise-unused archive member is a link anchor.
LO6RS_LINK_CLASS(sample::CArchiveOnly);
int main() {
    using namespace lo6rs;
    auto& all = class_registry();
    // Do not call accessors before checking startup registration.
    auto p = std::find_if(all.begin(), all.end(),
                          [](auto c) { return c->name().m_programmatic == "sample::Parent"; });
    auto d = std::find_if(all.begin(), all.end(),
                          [](auto c) { return c->name().m_programmatic == "sample::Child"; });
    auto a = std::find_if(all.begin(), all.end(),
                          [](auto c) { return c->name().m_programmatic == "sample::ArchiveOnly"; });
    if (p == all.end() || d == all.end() || a == all.end() || p >= d || (*d)->parent() != *p)
        return 1;
    auto placeholder_ptr = detail::make_unknown(**a);
    if (!placeholder_ptr || &placeholder_ptr->GetClassInfo() != *a)
        return 4;
    sample::CChild source, dest;
    source.m_value.m_value = 123;
    dest.m_value.m_value = 0;
    if (serialization::formats().size() != 4)
        return 2;
    for (auto f_ptr : serialization::formats()) {
        std::stringstream ss;
        serialization::write_object(ss, source, *f_ptr);
        serialization::read_object(ss, dest, *f_ptr);
        if (dest.m_value.m_value != 123)
            return 3;
    }
    std::cout << "multi-TU, archive anchor and fourth format: PASS\n";
}
