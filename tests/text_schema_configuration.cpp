#include <lo6rs/text_schema_configuration.hpp>
#include <lo6rs/self_reflection.hpp>
#include <iostream>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::serialization;
using namespace lo6rs::schema;
namespace {
void check(bool condition_bool, const char* message_ptr) {
    if (!condition_bool)
        throw std::runtime_error(message_ptr);
}
template <class F> void rejects(F action) {
    try {
        action();
    } catch (const CLegacyException&) {
        return;
    }
    throw std::runtime_error("expected Text schema configuration rejection");
}
struct CFixture : CObject {
    int m_number = 17;
    CFixture* m_pNext = nullptr;
    LO6RS_DECLARE_CLASS(CFixture, CObject);
};
LO6RS_BEGIN_CLASS(CFixture, "Text Schema Configuration Fixture")
LO6RS_PROPERTY_NAMED(m_number, "number", "Number", integer_type<int>());
LO6RS_PROPERTY_NAMED(m_pNext, "next", "Next", object_pointer_type<CFixture>());
LO6RS_END_CLASS()

std::string graph_bytes(const CTextRuntimeSchemaEnvelope& envelope, const CObject& root,
                        const CSchemaRegistry& codecs, const CContext& context = {}) {
    std::ostringstream out;
    envelope.writeGraph(out, root, codecs, context);
    return out.str();
}
void revisions() {
    const CTextRuntimeSchemaEnvelope direct[] = {
        {},
        CTextRuntimeSchemaEnvelope::mergeFriendly(),
        CTextRuntimeSchemaEnvelope::withClassLayouts(),
        CTextRuntimeSchemaEnvelope::withExtendedClassLayouts(),
        CTextRuntimeSchemaEnvelope::withScalarAndBitfieldLayouts(),
        CTextRuntimeSchemaEnvelope::withSelectedSchema(),
        CTextRuntimeSchemaEnvelope::withOptionalSchemaSections()};
    const CSchemaRegistry codecs;
    CFixture root;
    root.m_pNext = &root;
    CTextSchemaConfiguration declaration;
    for (std::uint32_t revision = 1; revision <= 7; ++revision) {
        declaration.m_revision = revision;
        const auto prepared = declaration.prepare();
        const auto bytes = graph_bytes(direct[revision - 1], root, codecs);
        check(graph_bytes(prepared, root, codecs) == bytes,
              "reflected Text envelope changed existing revision bytes");
        for (const auto* bootstrap_ptr :
             {&default_stream_text(), &default_stream_binary(), &default_stream_wire()}) {
            const auto data = bootstrap_ptr->encodeObject(declaration);
            CTextSchemaConfiguration restored;
            std::istringstream input(data);
            bootstrap_ptr->readObjectStrict(input, data.size(), restored);
            check(restored.m_revision == revision, "revision lost on bootstrap");
            const auto rebuilt = restored.prepare();
            check(graph_bytes(rebuilt, root, codecs) == bytes, "bootstrap changed prepared bytes");
            std::istringstream graph_input(bytes);
            auto graph = rebuilt.readGraph(graph_input, codecs, {});
            auto& loaded = dynamic_cast<CFixture&>(graph.root());
            check(loaded.m_number == 17 && loaded.m_pNext == &loaded,
                  "configured envelope lost cyclic object identity");
        }
        declaration.m_revision = revision == 1 ? 2 : 1;
        check(graph_bytes(prepared, root, codecs) == bytes,
              "editing a declaration changed an already prepared envelope");
    }
}
void policy_and_callback() {
    CTextSchemaConfiguration declaration;
    declaration.m_revision = 6;
    declaration.m_layoutPolicy = TextClassLayoutPolicy::SUPPLEMENTARY;
    declaration.m_declarationPolicy = TextRuntimeDeclarationPolicy::ON_DEMAND;
    const auto& cls = CFixture::GetStaticClassInfo();
    const CSchemaRegistry codecs;
    CFixture root;
    root.m_pNext = &root;
    const auto historical = [] {
        return CCompatibilityProfile{
            CName{"old", "Old"}, {{"number", "Old Number"}, {"next", "Next"}}, {}};
    };
    CContext writer;
    writer.knowledge().m_pAssetContext =
        memory::make_shared<CAssetContext>(CompatibilityMode::TRANSLATED);
    writer.knowledge().m_pAssetContext->select(cls, historical());
    auto bytes = graph_bytes(declaration.prepare(), root, codecs, writer);
    const auto fresh = [] {
        CContext context;
        context.knowledge().m_pAssetContext = memory::make_shared<CAssetContext>(
            CompatibilityMode::STRICT, CompatibilityMode::TRANSLATED);
        return context;
    };
    for (const auto* bootstrap_ptr :
         {&default_stream_text(), &default_stream_binary(), &default_stream_wire()}) {
        const auto config_bytes = bootstrap_ptr->encodeObject(declaration);
        CTextSchemaConfiguration restored;
        std::istringstream config_input(config_bytes);
        bootstrap_ptr->readObjectStrict(config_input, config_bytes.size(), restored);
        check(restored.m_layoutPolicy == TextClassLayoutPolicy::SUPPLEMENTARY &&
                  restored.m_declarationPolicy == TextRuntimeDeclarationPolicy::ON_DEMAND &&
                  restored.m_mismatchPolicy == TextClassLayoutMismatchPolicy::REQUIRE_MATCH,
              "policy changed during bootstrap");
        auto target = fresh();
        std::istringstream without_handler(bytes);
        rejects([&] { (void)restored.prepare().readGraph(without_handler, codecs, {}, target); });
        unsigned calls = 0;
        const auto prepared =
            restored.prepare([&](const CTextClassLayoutMismatch& event, const CContext& active) {
                check(&event.m_class == &cls, "wrong mismatch event from reflected plan");
                ++calls;
                active.transitionCompatibility(CompatibilityMode::TRANSLATED);
                active.selectCompatibility(cls, historical());
                return TextClassLayoutMismatchAction::RECHECK;
            });
        std::istringstream input(bytes);
        auto graph = prepared.readGraph(input, codecs, {}, target);
        check(calls == 1 && target.selectedProfile(cls) &&
                  dynamic_cast<CFixture&>(graph.root()).m_number == 17,
              "host-selected mismatch handler did not survive preparation");
        // A separately approved allow-mismatch policy skips notification but
        // cannot interpret the historical spelling without the shim.
        restored.m_mismatchPolicy = TextClassLayoutMismatchPolicy::ALLOW_MISMATCH;
        const auto allow = restored.prepare([&](const CTextClassLayoutMismatch&, const CContext&) {
            ++calls;
            return TextClassLayoutMismatchAction::REJECT;
        });
        auto missing_shim = fresh();
        std::istringstream no_shim(bytes);
        rejects([&] { (void)allow.readGraph(no_shim, codecs, {}, missing_shim); });
        check(calls == 1 && !missing_shim.selectedProfile(cls),
              "allow-mismatch invoked handler or installed shim");
    }
}
void selected_layout_evidence() {
    const auto& cls = CFixture::GetStaticClassInfo();
    const CSchemaRegistry codecs;
    CFixture root;
    root.m_pNext = &root;
    const auto historical = [] {
        return CCompatibilityProfile{
            CName{"old", "Old"}, {{"number", "Old Number"}, {"next", "Next"}}, {}};
    };
    const auto context = [&] {
        CContext result;
        result.knowledge().m_pAssetContext =
            memory::make_shared<CAssetContext>(CompatibilityMode::PERMISSIVE);
        result.knowledge().m_pAssetContext->select(cls, historical());
        return result;
    };
    for (const auto& envelope : {CTextRuntimeSchemaEnvelope::withClassLayouts(),
                                 CTextRuntimeSchemaEnvelope::withSelectedSchema()}) {
        auto selected = context();
        const auto bytes = graph_bytes(envelope, root, codecs, selected);
        std::istringstream inspect(bytes);
        (void)envelope.readGraphSchema(inspect);
        auto layouts = envelope.readClassLayouts(inspect);
        const CStoredClassDictionaryCodec stored(decimal_index(), quoted_string());
        const auto original = stored.encode(layouts);
        const auto position = bytes.find(original);
        check(position != std::string::npos &&
                  layouts.back().m_properties.front().m_name == "Old Number",
              "missing selected layout evidence fixture");
        // Contradict only the layout evidence, not the actual object body.
        layouts.back().m_properties.front().m_name = "Bad Number";
        auto changed = bytes;
        changed.replace(position, original.size(), stored.encode(layouts));
        unsigned calls = 0;
        const auto accepting = envelope.withClassLayoutMismatchHandler(
            [&](const CTextClassLayoutMismatch&, const CContext&) {
                ++calls;
                return TextClassLayoutMismatchAction::ACCEPT;
            });
        const auto advisory =
            accepting.withClassLayoutMismatchPolicy(TextClassLayoutMismatchPolicy::ALLOW_MISMATCH);
        for (const auto& reader : {accepting, advisory}) {
            std::istringstream good(bytes);
            auto graph = reader.readGraph(good, codecs, {}, selected);
            check(dynamic_cast<CFixture&>(graph.root()).m_number == 17 && calls == 0,
                  "matching selected layout invoked mismatch handler");
            std::istringstream bad(changed);
            rejects([&] { (void)reader.readGraph(bad, codecs, {}, selected); });
            check(calls == 0 && selected.selectedProfile(cls),
                  "contradictory selected layout reached advisory handler");
        }
        // Even if a callback installs the shim, accepting still cannot waive
        // the contradiction between that shim and the supplied layout.
        CContext transitioning;
        transitioning.knowledge().m_pAssetContext = memory::make_shared<CAssetContext>(
            CompatibilityMode::STRICT, CompatibilityMode::PERMISSIVE);
        const auto installing = envelope.withClassLayoutMismatchHandler(
            [&](const CTextClassLayoutMismatch&, const CContext& active) {
                active.transitionCompatibility(CompatibilityMode::PERMISSIVE);
                active.selectCompatibility(cls, historical());
                return TextClassLayoutMismatchAction::ACCEPT;
            });
        std::istringstream bad(changed);
        rejects([&] { (void)installing.readGraph(bad, codecs, {}, transitioning); });
        check(transitioning.knowledge().m_pAssetContext->mode() == CompatibilityMode::STRICT &&
                  !transitioning.selectedProfile(cls),
              "failed shim installation was not rolled back");
    }
}

void metadata_emission_configuration() {
    CTextSchemaConfigurationV2 declaration;
    declaration.m_base.m_revision = 7;
    declaration.m_base.m_layoutPolicy = TextClassLayoutPolicy::SUPPLEMENTARY;
    declaration.m_base.m_declarationPolicy = TextRuntimeDeclarationPolicy::ON_DEMAND;
    CFixture root;
    root.m_pNext = &root;
    const CSchemaRegistry codecs;
    const auto legacy_bytes = graph_bytes(declaration.m_base.prepare(), root, codecs);
    check(graph_bytes(declaration.prepare(), root, codecs) == legacy_bytes,
          "version 2 default changed version 1 prepared bytes");
    for (auto emission : {TextSchemaEmission::ALL, TextSchemaEmission::DECLARATIONS_ONLY,
                          TextSchemaEmission::LAYOUTS_ONLY, TextSchemaEmission::NONE}) {
        declaration.m_emission = emission;
        const auto expected =
            graph_bytes(declaration.m_base.prepare().withMetadataEmission(emission), root, codecs);
        const auto prepared = declaration.prepare();
        for (const auto* bootstrap_ptr :
             {&default_stream_text(), &default_stream_binary(), &default_stream_wire()}) {
            const auto bytes = bootstrap_ptr->encodeObject(declaration);
            CTextSchemaConfigurationV2 restored;
            std::istringstream input(bytes);
            bootstrap_ptr->readObjectStrict(input, bytes.size(), restored);
            check(restored.m_version == 2 && restored.m_base.m_version == 1 &&
                      restored.m_base.m_revision == 7 && restored.m_emission == emission &&
                      restored.m_base.m_layoutPolicy == TextClassLayoutPolicy::SUPPLEMENTARY &&
                      restored.m_base.m_declarationPolicy ==
                          TextRuntimeDeclarationPolicy::ON_DEMAND,
                  "version 2 lost configuration during bootstrap");
            const auto configured = restored.prepare();
            check(graph_bytes(configured, root, codecs) == expected,
                  "version 2 did not preserve emission selection");
            std::istringstream graph_input(expected);
            auto graph = configured.readGraph(graph_input, codecs, {});
            auto& loaded = dynamic_cast<CFixture&>(graph.root());
            check(loaded.m_pNext == &loaded && loaded.m_number == root.m_number,
                  "version 2 emission lost graph identity or value");
        }
        declaration.m_emission = TextSchemaEmission::ALL;
        check(graph_bytes(prepared, root, codecs) == expected,
              "declaration edit changed previously prepared envelope");
    }
    declaration.m_version = 1;
    rejects([&] { (void)declaration.prepare(); });
    declaration.m_version = 2;
    declaration.m_base.m_version = 2;
    rejects([&] { (void)declaration.prepare(); });
    declaration.m_base.m_version = 1;
    declaration.m_emission = static_cast<TextSchemaEmission>(99);
    rejects([&] { (void)declaration.prepare(); });
    declaration.m_emission = TextSchemaEmission::NONE;
    declaration.m_base.m_revision = 6;
    rejects([&] { (void)declaration.prepare(); });
    declaration.m_emission = TextSchemaEmission::ALL;
    check(graph_bytes(declaration.prepare(), root, codecs) ==
              graph_bytes(declaration.m_base.prepare(), root, codecs),
          "version 2 changed legacy envelope behavior");
    declaration.replaceGenericData(std::make_unique<CGenericData>());
    rejects([&] { (void)declaration.prepare(); });
    declaration.replaceGenericData(nullptr);
    declaration.m_base.replaceGenericData(std::make_unique<CGenericData>());
    rejects([&] { (void)declaration.prepare(); });
}
void invalid_declarations() {
    CTextSchemaConfiguration declaration;
    declaration.m_version = 2;
    rejects([&] { (void)declaration.prepare(); });
    declaration.m_version = 1;
    for (std::uint32_t revision : {0u, 8u}) {
        declaration.m_revision = revision;
        rejects([&] { (void)declaration.prepare(); });
    }
    declaration.m_revision = 1;
    declaration.m_layoutPolicy = TextClassLayoutPolicy::SUPPLEMENTARY;
    rejects([&] { (void)declaration.prepare(); });
    declaration.m_layoutPolicy = TextClassLayoutPolicy::EXACT;
    declaration.m_mismatchPolicy = TextClassLayoutMismatchPolicy::ALLOW_MISMATCH;
    rejects([&] { (void)declaration.prepare(); });
    declaration.m_mismatchPolicy = TextClassLayoutMismatchPolicy::REQUIRE_MATCH;
    rejects([&] {
        (void)declaration.prepare([](const CTextClassLayoutMismatch&, const CContext&) {
            return TextClassLayoutMismatchAction::ACCEPT;
        });
    });
    declaration.m_declarationPolicy = TextRuntimeDeclarationPolicy::ON_DEMAND;
    (void)declaration.prepare(); // Revisions without layout evidence support on-demand.
    declaration.m_revision = 6;
    rejects([&] { (void)declaration.prepare(); });
    declaration.m_layoutPolicy = static_cast<TextClassLayoutPolicy>(99);
    rejects([&] { (void)declaration.prepare(); });
    declaration.m_layoutPolicy = TextClassLayoutPolicy::SUPPLEMENTARY;
    declaration.m_declarationPolicy = static_cast<TextRuntimeDeclarationPolicy>(99);
    rejects([&] { (void)declaration.prepare(); });
    declaration.m_declarationPolicy = TextRuntimeDeclarationPolicy::ON_DEMAND;
    declaration.m_mismatchPolicy = static_cast<TextClassLayoutMismatchPolicy>(99);
    rejects([&] { (void)declaration.prepare(); });
    declaration.m_mismatchPolicy = TextClassLayoutMismatchPolicy::REQUIRE_MATCH;
    declaration.replaceGenericData(std::make_unique<CGenericData>());
    rejects([&] { (void)declaration.prepare(); });
    declaration.replaceGenericData(nullptr);
    (void)declaration.prepare();
}
} // namespace
int main() try {
    initialize_self_reflection();
    revisions();
    policy_and_callback();
    selected_layout_evidence();
    invalid_declarations();
    metadata_emission_configuration();
    std::cout << "Text schema configuration PASS\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
