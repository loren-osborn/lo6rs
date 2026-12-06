#include <lo6rs/lo6rs.hpp>
#include <lo6rs/script_class_declarations.hpp>
#include "metadata_contract/custom.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::scripting;
using namespace lo6rs::serialization;
#define LO6RS_TEST_CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
template <class F> void rejects(F f) {
    try {
        f();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error("expected rejection");
}
struct CActor : CObject {
    virtual int decide(int energy) const = 0;
    LO6RS_DECLARE_CLASS(CActor, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CActor, "Actor", "Actor")
LO6RS_CLASS_METADATA("version", 1);
#define DEFINE_EACH_METHOD_FOR_LO6RS(X)                                                            \
    X(                                                                                             \
        required, int, decide, "decide", ([[maybe_unused]] int energy), const, (energy), "Decide", \
        { throw std::logic_error("unknown decision"); }, integer_type<int>(0, 100),                \
        integer_type<int>(0, 100))
LO6RS_END_CLASS()
#undef DEFINE_EACH_METHOD_FOR_LO6RS
struct CBridge : CRuntimeDefined<CActor> {
    using CRuntimeDefined<CActor>::CRuntimeDefined;
    int decide(int energy) const override {
        return memory::any_cast<int>(
            dispatch_runtime_method(CObjectView(*this), "decide", {energy}));
    }
};
Array declaration(std::string name, std::string parent, double initial, std::string function) {
    return {
        name,
        name,
        parent,
        Array{
            CValue(Array{std::string("threshold"), std::string("Threshold"), std::string("bounded"),
                        Array{initial}, Array{CValue(Array{std::string("priority"), 2.0})}})},
        Array{CValue(Array{std::string("version"), 3.0}), CValue(Array{std::string("tag"), 42.0})},
        Array{CValue(Array{std::string("decide"), function})}};
}
struct CHost {
    std::shared_ptr<CSession> m_pSession = std::make_shared<CSession>();
    CClassDeclarations m_declarations;
    CHost()
        : m_declarations(m_pSession,
                       [weak = std::weak_ptr(m_pSession)](std::string_view name) -> CSession::Callable {
                           if (name != "hunt" && name != "graze")
                               throw std::invalid_argument("unknown callable");
                           return [weak, hunt = name == "hunt"](const Array& args) -> CValue {
                               auto active_ptr = weak.lock();
                               if (!active_ptr)
                                   throw std::runtime_error("expired");
                               auto token = std::get<CObjectToken>(args.at(0));
                               rejects([&] { active_ptr->set(token, "threshold", 0.0); });
                               auto threshold = std::get<double>(active_ptr->get(token, "threshold"));
                               return std::get<double>(args.at(1)) < threshold ? (hunt ? 1.0 : 3.0)
                                                                               : (hunt ? 2.0 : 4.0);
                           };
                       }) {
        m_declarations.allowBase(CActor::staticClassInfo(), [](const CClassInfo& info) {
            return std::make_unique<CBridge>(info);
        });
        m_declarations.allowType<int>(
            "bounded", [](CSession& s, const std::optional<CValue>& initial) {
                auto type_ptr = integer_type<int>(0, 100);
                return initial ? integer_type<int>(
                                     0, 100, memory::any_cast<int>(s.decodeValue(*type_ptr, *initial)))
                               : type_ptr;
            });
        m_pSession->registerValueConversion<CTag>(
            [](const CTag& t) -> CValue { return static_cast<double>(t.m_code); },
            [](const CValue& v) -> CTag {
                if (std::get<double>(v) != 42.0)
                    throw std::invalid_argument("invalid tag");
                return {42};
            });
    }
};
const CFormat* g_formatsToTest[] = {&format<CText>(), &format<CBinary>(), &format<CWire>()};
void produce(CHost& host, const std::filesystem::path& dir) {
    auto& declarations = host.m_declarations;
    auto& session = host.m_pSession;
    auto& hunter = declarations.define(declaration("Hunter", "Actor", 10, "hunt"));
    auto& grazer = declarations.define(declaration("Grazer", "Actor", 20, "graze"));
    auto a_ptr = hunter.create(), b_ptr = grazer.create();
    const auto& native_a = *a_ptr;
    const auto& native_b = *b_ptr;
    LO6RS_TEST_CHECK(typeid(native_a) == typeid(native_b));
    LO6RS_TEST_CHECK(dynamic_cast<CActor&>(*a_ptr).decide(15) == 2 && dynamic_cast<CActor&>(*b_ptr).decide(15) == 3);
    LO6RS_TEST_CHECK(memory::any_cast<int>(hunter.metadata("version").m_value) == 3);
    LO6RS_TEST_CHECK(memory::any_cast<CTag>(hunter.metadata("tag").m_value).m_code == 42);
    LO6RS_TEST_CHECK(memory::any_cast<int>(hunter.property("threshold").metadata("priority").m_value) == 2);
    session->set(session->bind(*a_ptr), "threshold", 30.0);
    LO6RS_TEST_CHECK(dynamic_cast<CActor&>(*a_ptr).decide(15) == 1);
    auto& child = declarations.define(
        Array{std::string("Child"), std::string("Child"), std::string("Hunter"), Array{},
              Array{CValue(Array{std::string("version"), 1.0})}, Array{}});
    LO6RS_TEST_CHECK(dynamic_cast<CActor&>(*child.create()).decide(15) == 2);
    for (std::size_t i = 0; i < std::size(g_formatsToTest); ++i) {
        std::ofstream out(dir / std::to_string(i), std::ios::binary);
        write_graph(out, *a_ptr, *g_formatsToTest[i]);
        LO6RS_TEST_CHECK(out);
    }
    auto n = class_registry().size();
    rejects([&] { declarations.define(declaration("BadDefault", "Actor", 101, "hunt")); });
    rejects([&] { declarations.define(declaration("BadBase", "lo6rs::CObject", 10, "hunt")); });
    rejects([&] { declarations.define(declaration("BadParent", "Unregistered", 10, "hunt")); });
    rejects([&] { declarations.define(declaration("BadMethod", "Actor", 10, "missing")); });
    rejects([&] { declarations.define(declaration("Hunter", "Actor", 10, "hunt")); });
    auto bad = declaration("BadMetadata", "Actor", 10, "hunt");
    bad[4] = Array{};
    rejects([&] { declarations.define(bad); });
    bad = declaration("BadMetadataType", "Actor", 10, "hunt");
    std::get<Array>(std::get<Array>(bad[4])[0])[1] = std::string("three");
    rejects([&] { declarations.define(bad); });
    bad = declaration("BadCustomMetadata", "Actor", 10, "hunt");
    std::get<Array>(std::get<Array>(bad[4])[1])[1] = 43.0;
    rejects([&] { declarations.define(bad); });
    bad = declaration("BadPropertyMetadata", "Actor", 10, "hunt");
    std::get<Array>(std::get<Array>(bad[3])[0])[4] = Array{};
    rejects([&] { declarations.define(bad); });
    bad = declaration("BadType", "Actor", 10, "hunt");
    std::get<Array>(std::get<Array>(bad[3])[0])[2] = std::string("unlisted");
    rejects([&] { declarations.define(bad); });
    bad = declaration("MissingMethod", "Actor", 10, "hunt");
    bad[5] = Array{};
    rejects([&] { declarations.define(bad); });
    bad = declaration("DuplicateProperty", "Actor", 10, "hunt");
    auto& properties = std::get<Array>(bad[3]);
    properties.push_back(properties.front());
    rejects([&] { declarations.define(bad); });
    bad = declaration("DuplicateMetadata", "Actor", 10, "hunt");
    auto& metadata = std::get<Array>(bad[4]);
    metadata.push_back(metadata.front());
    rejects([&] { declarations.define(bad); });
    bad = declaration("DuplicateMethod", "Actor", 10, "hunt");
    auto& methods = std::get<Array>(bad[5]);
    methods.push_back(methods.front());
    rejects([&] { declarations.define(bad); });
    bad = declaration("BadDefaults", "Actor", 10, "hunt");
    std::get<Array>(std::get<Array>(bad[3])[0])[3] = Array{1.0, 2.0};
    rejects([&] { declarations.define(bad); });
    rejects([&] { declarations.define(Array{}); });
    LO6RS_TEST_CHECK(class_registry().size() == n);
    session.reset();
    rejects([&] { dynamic_cast<CActor&>(*a_ptr).decide(15); });
    rejects([&] { declarations.define(declaration("Expired", "Actor", 10, "hunt")); });
}
void consume(CHost& host, const std::filesystem::path& dir) {
    LO6RS_TEST_CHECK(std::none_of(class_registry().begin(), class_registry().end(),
                       [](auto cls) { return cls->name().m_programmatic == "Hunter"; }));
    CContext context;
    int loads = 0;
    context.m_loadGraphClass = [&](std::string_view name, const CFormat&) {
        LO6RS_TEST_CHECK(name == "Hunter");
        ++loads;
        host.m_declarations.define(declaration("Hunter", "Actor", 10, "hunt"));
    };
    for (std::size_t i = 0; i < std::size(g_formatsToTest); ++i) {
        std::ifstream in(dir / std::to_string(i), std::ios::binary);
        LO6RS_TEST_CHECK(in);
        std::string bytes{std::istreambuf_iterator<char>(in), {}};
        if (i == 0) {
            std::istringstream strict(bytes);
            rejects([&] { read_graph(strict, *g_formatsToTest[i]); });
            CContext recovery;
            recovery.m_unknownClasses = UnknownClassPolicy::PRESERVE;
            recovery.m_unknownFields = UnknownFieldPolicy::PRESERVE;
            std::istringstream unresolved(bytes);
            auto unknown = read_graph(unresolved, *g_formatsToTest[i], recovery);
            LO6RS_TEST_CHECK(unknown.unknownClasses().size() == 1);
            std::ostringstream replay;
            write_graph(replay, unknown, *g_formatsToTest[i], recovery);
            LO6RS_TEST_CHECK(replay.str() == bytes);
        }
        std::istringstream data(bytes);
        auto graph = read_graph(data, *g_formatsToTest[i], context);
        auto& actor = dynamic_cast<CActor&>(graph.root());
        LO6RS_TEST_CHECK(actor.decide(15) == 1);
        LO6RS_TEST_CHECK(actor.classInfo().property("threshold").get<int>(actor) == 30);
        LO6RS_TEST_CHECK(graph.unknownClasses().empty() && loads == 1);
        std::ostringstream replay;
        write_graph(replay, graph, *g_formatsToTest[i], context);
        LO6RS_TEST_CHECK(replay.str() == bytes);
    }
}
int main(int argc, char** argv_ptr) {
    try {
        LO6RS_TEST_CHECK(argc == 3);
        CHost host;
        if (std::string_view(argv_ptr[1]) == "produce")
            produce(host, argv_ptr[2]);
        else if (std::string_view(argv_ptr[1]) == "consume")
            consume(host, argv_ptr[2]);
        else
            throw std::invalid_argument("unknown test mode");
        std::cout << "engine-neutral declarations " << argv_ptr[1] << ": PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
