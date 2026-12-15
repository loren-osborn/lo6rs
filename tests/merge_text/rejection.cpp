#include "fixture.hpp"

void rejection_cases() {
    const auto& f = format<CText>();
    auto preserve = preserve_classes();
    auto missing = missing_document();
    const auto& custom = format<CCustomTreeBody>();
    std::istringstream custom_known(EXPECTED);
    LO6RS_TEST_CHECK(read_tree(custom_known, custom, preserve));
    std::istringstream custom_in(missing);
    LO6RS_TEST_THROWS(read_tree(custom_in, custom, preserve));
    CContext denied;
    denied.policy().m_allowGraphClass = [](const CClassInfo& c) {
        return &c != &COther::GetStaticClassInfo();
    };
    LO6RS_TEST_THROWS(read(EXPECTED, denied));
    CContext small;
    small.limits().m_maxCollection = 2;
    LO6RS_TEST_THROWS(read(EXPECTED, small));
    CContext shallow;
    shallow.limits().m_maxDepth = 2;
    LO6RS_TEST_THROWS(read(EXPECTED, shallow));
    LO6RS_TEST_THROWS(read(EXPECTED.substr(0, EXPECTED.size() - 3)));
    auto root = make_root();
    auto a_ptr = root.m_children.front();
    root.m_children.push_back(a_ptr);
    std::ostringstream duplicate;
    LO6RS_TEST_THROWS(write_tree(duplicate, root, f));
    LO6RS_TEST_CHECK(duplicate.str().empty());
}
