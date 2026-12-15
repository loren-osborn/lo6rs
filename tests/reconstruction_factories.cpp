#include <lo6rs/lo6rs.hpp>
#include <lo6rs/detail/object_construction.hpp>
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
namespace {
enum class RecoveryResult { NULL_OBJECT, WRONG_CLASS, COMPATIBLE };
RecoveryResult g_recoveryResult = RecoveryResult::NULL_OBJECT;
int g_recoveryCalls = 0;
} // namespace
std::unique_ptr<CObject> CRecoveryBase::lo6rsMakeCustomUnknown() {
    ++g_recoveryCalls;
    switch (g_recoveryResult) {
    case RecoveryResult::NULL_OBJECT:
        return {};
    case RecoveryResult::WRONG_CLASS:
        return std::make_unique<CUnknownObject>();
    case RecoveryResult::COMPATIBLE:
        return std::make_unique<CRecoveryBase>();
    }
    throw std::logic_error("invalid test factory selection");
}
namespace {
const bool REGISTERED = [] {
    lo6rs::detail::unknown_factories().emplace_back(&CRecoveryBase::GetStaticClassInfo,
                                                    &CRecoveryBase::lo6rsMakeCustomUnknown);
    return true;
}();
} // namespace
LO6RS_BEGIN_CLASS_NAMED(CRecoveryBase, "RecoveryBase", "Recovery Base")
LO6RS_PROFILE("game", "Game", {});
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CKnownRecovery, "KnownRecovery", "Known Recovery")
LO6RS_END_CLASS()

static void check(bool condition, const char* message_cstr) {
    if (!condition)
        throw std::runtime_error(message_cstr);
}

template <class Operation> static void rejects(Operation&& operation) {
    try {
        operation();
    } catch (const CLegacyException&) {
        return;
    }
    throw std::runtime_error("invalid reconstruction accepted");
}

static void check_recovery_factory(bool graph_bool) {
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
    c.policy().m_unknownRootBase = CClassReference(&CRecoveryBase::GetStaticClassInfo);
    for (auto result :
         {RecoveryResult::NULL_OBJECT, RecoveryResult::WRONG_CLASS, RecoveryResult::COMPATIBLE}) {
        g_recoveryResult = result;
        std::istringstream in(bytes);
        auto verify = [](const CObject& object) {
            const auto* data_ptr = object.genericData();
            check(&object.GetClassInfo() == &CRecoveryBase::GetStaticClassInfo(),
                  "incorrect placeholder class");
            check(data_ptr && data_ptr->m_unknownClassName == "Missing Recovery" &&
                      data_ptr->m_unknownBase.get() == &CRecoveryBase::GetStaticClassInfo(),
                  "missing original class evidence");
        };
        auto read = [&] {
            if (graph_bool) {
                auto graph = read_graph_permissive<CRecoveryBase>(in, f, c);
                verify(graph.root());
            } else {
                auto object_ptr = read_tree_permissive<CRecoveryBase>(in, f, c);
                verify(*object_ptr);
            }
        };
        if (result == RecoveryResult::COMPATIBLE)
            read();
        else
            rejects(read);
    }
}

static void check_selected_recovery(bool graph_bool) {
    CKnownRecovery original;
    const auto& f = format<CText>();
    std::ostringstream out;
    if (graph_bool)
        write_graph(out, original, f);
    else
        write_tree(out, original, f);
    auto bytes = out.str();
    const auto position = bytes.find("Known Recovery");
    check(position != std::string::npos, "missing expected class label");
    bytes.replace(position, std::string_view("Known Recovery").size(), "Missing Recovery");
    CContext native;
    native.policy().m_unknownRootBase = CClassReference(&CRecoveryBase::GetStaticClassInfo);
    native.policy().m_unknownClasses = UnknownClassPolicy::PRESERVE;
    native.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
    g_recoveryResult = RecoveryResult::COMPATIBLE;
    std::istringstream valid(bytes);
    auto check_export = [&](const auto& recovered) {
        CContext selected = native;
        selected.select(CRecoveryBase::GetStaticClassInfo(), "game");
        int authorization_calls = 0;
        selected.policy().m_allowUnknownGraphClass = [&](std::string_view, const CClassInfo&) {
            ++authorization_calls;
            return true;
        };
        g_recoveryCalls = 0;
        std::istringstream denied(bytes);
        rejects([&] {
            if (graph_bool)
                (void)read_graph_permissive<CRecoveryBase>(denied, f, selected);
            else
                (void)read_tree_permissive<CRecoveryBase>(denied, f, selected);
        });
        check(g_recoveryCalls == 0 && authorization_calls == 0,
              "selected profile reached unknown class recovery callbacks");
        std::ostringstream rejected;
        rejects([&] {
            if constexpr (std::is_same_v<std::remove_cvref_t<decltype(recovered)>, CObjectGraph>)
                write_graph(rejected, recovered, f, selected);
            else
                write_tree(rejected, *recovered, f, selected);
        });
        check(rejected.str().empty() && authorization_calls == 0,
              "selected profile reached opaque export authorization");
        std::ostringstream replay;
        if constexpr (std::is_same_v<std::remove_cvref_t<decltype(recovered)>, CObjectGraph>)
            write_graph(replay, recovered, f, native);
        else
            write_tree(replay, *recovered, f, native);
        check(replay.str() == bytes, "rejected context damaged native opaque replay");
    };
    if (graph_bool)
        check_export(read_graph_permissive<CRecoveryBase>(valid, f, native));
    else
        check_export(read_tree_permissive<CRecoveryBase>(valid, f, native));
}

static void check_parameter_factory() {
    using lo6rs::serialization::detail::construct_document_object;
    using lo6rs::serialization::detail::ParameterFactory;
    const auto& cls = CKnownRecovery::GetStaticClassInfo();
    CContext context;
    const ParameterFactory valid = [](std::istream& in, const CClassInfo& expected,
                                      const CContext&) -> std::unique_ptr<CObject> {
        check(&expected == &CKnownRecovery::GetStaticClassInfo(), "wrong expected class");
        if (in.get() != 'x') {
            in.setstate(std::ios::failbit);
        }
        return std::make_unique<CKnownRecovery>();
    };
    std::istringstream normal("x!");
    auto object_ptr = construct_document_object(normal, cls, valid, context);
    check(&object_ptr->GetClassInfo() == &cls && normal.get() == '!',
          "parameter factory did not preserve the following byte");
    std::istringstream empty;
    rejects([&] { (void)construct_document_object(empty, cls, valid, context); });
    const ParameterFactory null_factory = [](std::istream&, const CClassInfo&,
                                             const CContext&) -> std::unique_ptr<CObject> {
        return {};
    };
    const ParameterFactory wrong_factory = [](std::istream&, const CClassInfo&,
                                              const CContext&) -> std::unique_ptr<CObject> {
        return std::make_unique<CRecoveryBase>();
    };
    std::istringstream input("!");
    rejects([&] { (void)construct_document_object(input, cls, null_factory, context); });
    rejects([&] { (void)construct_document_object(input, cls, wrong_factory, context); });
    auto default_ptr = construct_document_object(input, cls, nullptr, context);
    check(&default_ptr->GetClassInfo() == &cls && input.get() == '!',
          "default construction consumed parameters");
}

int main(int argc, char** argv_ptr) {
    try {
        if (argc == 1 || std::string_view(argv_ptr[1]) == "graph")
            check_recovery_factory(true);
        if (argc == 1 || std::string_view(argv_ptr[1]) == "tree")
            check_recovery_factory(false);
        if (argc == 1) {
            check_selected_recovery(true);
            check_selected_recovery(false);
            check_parameter_factory();
        }
        std::cout << "reconstruction factory contracts PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
