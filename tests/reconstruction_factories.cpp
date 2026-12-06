#include <lo6rs/lo6rs.hpp>
#include <iostream>

using namespace lo6rs;
using namespace lo6rs::serialization;

// Explicit custom recovery factories are trusted application code, but an
// invalid return value must be rejected before dereferencing the result.
struct CRecoveryBase : CObject {
    LO6RS_DECLARE_CLASS_CUSTOM_BRIDGES(CRecoveryBase, CObject);
};
struct CKnownRecovery : CRecoveryBase {
    LO6RS_DECLARE_CLASS(CKnownRecovery, CRecoveryBase);
};
std::unique_ptr<CObject> CRecoveryBase::lo6rsMakeCustomUnknown() {
    return {};
}
namespace {
const bool REGISTERED = [] {
    lo6rs::detail::unknown_factories().emplace_back(&CRecoveryBase::staticClassInfo,
                                                    &CRecoveryBase::lo6rsMakeCustomUnknown);
    return true;
}();
} // namespace
LO6RS_BEGIN_CLASS_NAMED(CRecoveryBase, "RecoveryBase", "Recovery Base")
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CKnownRecovery, "KnownRecovery", "Known Recovery")
LO6RS_END_CLASS()

static void check_null_factory(bool graph_bool) {
    CKnownRecovery original;
    const auto& f = format<CText>();
    std::ostringstream out;
    if (graph_bool)
        write_graph(out, original, f);
    else
        write_tree(out, original, f);
    auto bytes = out.str();
    auto position = bytes.find("Known Recovery");
    if (position == std::string::npos)
        throw std::runtime_error("missing expected class label");
    bytes.replace(position, std::string_view("Known Recovery").size(), "Missing Recovery");
    CContext c;
    c.m_pUnknownRootBase = &CRecoveryBase::staticClassInfo();
    std::istringstream in(bytes);
    try {
        if (graph_bool)
            (void)read_graph_permissive<CRecoveryBase>(in, f, c);
        else
            (void)read_tree_permissive<CRecoveryBase>(in, f, c);
    } catch (const CError&) {
        return;
    }
    throw std::runtime_error("null recovery factory was accepted");
}
int main(int argc, char** argv_ptr) {
    try {
        if (argc == 1 || std::string_view(argv_ptr[1]) == "graph")
            check_null_factory(true);
        if (argc == 1 || std::string_view(argv_ptr[1]) == "tree")
            check_null_factory(false);
        std::cout << "reconstruction factory rejection PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
