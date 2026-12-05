#include "fixture.hpp"

void rejection_cases() {
    const auto& f = format<MergeText>();
    auto preserve = preserve_classes();
    auto missing = missing_document();
    const auto& custom = format<CCustomTreeBody>();
    std::istringstream custom_known(expected);
    CHECK(read_tree(custom_known, custom, preserve));
    std::istringstream custom_in(missing);
    THROWS(read_tree(custom_in, custom, preserve));
    CContext denied;
    denied.m_allowGraphClass = [](const CClassInfo& c) {
        return &c != &COther::staticClassInfo();
    };
    THROWS(read(expected, denied));
    CContext small;
    small.m_maxCollection = 2;
    THROWS(read(expected, small));
    CContext shallow;
    shallow.m_maxDepth = 2;
    THROWS(read(expected, shallow));
    THROWS(read(expected.substr(0, expected.size() - 3)));
    auto root = make_root();
    auto a = root.children.front();
    root.children.push_back(a);
    std::ostringstream duplicate;
    THROWS(write_tree(duplicate, root, f));
    CHECK(duplicate.str().empty());
}
