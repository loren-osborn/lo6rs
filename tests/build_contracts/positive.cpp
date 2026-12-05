#include "registered.hpp"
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
    auto placeholder = detail::make_unknown(**a);
    if (!placeholder || &placeholder->classInfo() != *a)
        return 4;
    sample::CChild source, dest;
    source.value.value = 123;
    dest.value.value = 0;
    if (serialization::formats().size() != 4)
        return 2;
    for (auto f : serialization::formats()) {
        std::stringstream ss;
        serialization::write_object(ss, source, *f);
        serialization::read_object(ss, dest, *f);
        if (dest.value.value != 123)
            return 3;
    }
    std::cout << "multi-TU, archive anchor and fourth format: PASS\n";
}
