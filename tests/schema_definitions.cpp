#include <lo6rs/lo6rs.hpp>
#include <lo6rs/self_reflection.hpp>
#include <lo6rs/schema_definitions.hpp>
#include <lo6rs/configured_stream.hpp>
#include <lo6rs/text_runtime_schema.hpp>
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
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error("expected schema rejection");
}
struct CBase : CObject {
    int m_native = 9;
    CBase* m_pNext = nullptr;
    LO6RS_DECLARE_CLASS(CBase, CObject);
};
LO6RS_BEGIN_CLASS(CBase, "Schema Base")
LO6RS_PROPERTY_NAMED(m_native, "native", "Native", integer_type<int>());
LO6RS_PROPERTY_NAMED(m_pNext, "next", "Next", object_pointer_type<CBase>());
LO6RS_END_CLASS()
RuntimeClassFactory factory() {
    return [](const CClassInfo& cls) { return std::make_unique<CRuntimeDefined<CBase>>(cls); };
}
CContext environment(CompatibilityMode mode = CompatibilityMode::TRANSLATED) {
    CContext result;
    result.knowledge().m_pAssetContext = memory::make_shared<CAssetContext>(mode);
    return result;
}
struct CNativeEnvelope : CObject {
    CBase m_embedded;
    LO6RS_DECLARE_CLASS(CNativeEnvelope, CObject);
};
LO6RS_BEGIN_CLASS(CNativeEnvelope, "Native Envelope")
LO6RS_PROPERTY_NAMED(m_embedded, "embedded", "Embedded", object_type<CBase>());
LO6RS_END_CLASS()

void native_layout_envelope() {
    CSchemaDocument empty;
    const auto options = environment();
    const CSchemaNativeBase trusted{&CBase::GetStaticClassInfo(), factory()};
    check(tryValidateSchemaInstallation(empty, options, {&trusted, 1}).hasValue(),
          "valid installation prerequisites");
    check(tryValidateSchemaInstallation(empty, CContext{}, {}).encounteredError(),
          "missing asset context");
    empty.m_version = 2;
    check(tryValidateSchemaInstallation(empty, options, {}).encounteredError(),
          "unsupported version");
    empty.m_version = 1;
    const CSchemaNativeBase invalid_base{nullptr, {}};
    check(tryValidateSchemaInstallation(empty, options, {&invalid_base, 1}).encounteredError(),
          "invalid native bridge");
    const CSchemaNativeBase duplicate[] = {trusted, trusted};
    check(tryValidateSchemaInstallation(empty, options, duplicate).encounteredError(),
          "duplicate native bridge");
    check(
        tryValidateSchemaInstallation(empty, environment(CompatibilityMode::STRICT), {&trusted, 1})
            .encounteredError(),
        "strict context cannot install schema");
    CSchemaDocument ancestry;
    auto& parent = ancestry.m_classes.emplace_back();
    parent.m_programmatic = "Sprint42Parent";
    parent.m_human = "Sprint 42 Parent";
    parent.m_parent = std::string(trusted.m_pClass->name().m_programmatic);
    check(tryValidateSchemaInstallation(ancestry, options, {&trusted, 1}).hasValue(),
          "authorized native schema parent");
    auto& child = ancestry.m_classes.emplace_back();
    child.m_programmatic = "Sprint42Child";
    child.m_human = "Sprint 42 Child";
    child.m_bParentLocal = true;
    child.m_parent = "Sprint42Parent";
    check(tryValidateSchemaInstallation(ancestry, options, {&trusted, 1}).hasValue(),
          "ordered schema inheritance");
    child.m_parent = "missing";
    check(tryValidateSchemaInstallation(ancestry, options, {&trusted, 1}).encounteredError(),
          "unresolved local parent");
    child.m_parent = "Sprint42Parent";
    auto shallow = options;
    shallow.limits().m_maxDepth = 1;
    check(tryValidateSchemaInstallation(ancestry, shallow, {&trusted, 1}).encounteredError(),
          "schema inheritance depth");
    CSchemaDocument sample;
    CContext limits;
    limits.limits().m_maxCollection = 1;
    limits.limits().m_maxGraphBytes = 3;
    sample.m_classes.emplace_back().m_programmatic = "abc";
    check(tryValidateSchemaLimits(sample, limits).hasValue(), "exact byte budget");
    auto& field = sample.m_classes.front().m_properties.emplace_back();
    field.m_type.m_arguments.emplace_back(std::string("x"));
    check(tryValidateSchemaLimits(sample, limits).encounteredError(), "argument string budget");
    limits.limits().m_maxGraphBytes = 4;
    check(tryValidateSchemaLimits(sample, limits).hasValue(), "exact argument budget");
    field.m_type.m_arguments.emplace_back(1.0);
    check(tryValidateSchemaLimits(sample, limits).encounteredError(), "argument count");
    sample.m_classes.emplace_back();
    check(tryValidateSchemaLimits(sample, limits).encounteredError(), "class count");
    const auto integer = tryNumericArgument<int>(std::uint64_t{3});
    check(integer.hasValue() && integer.value() == 3, "integer");
    check(tryNumericArgument<unsigned char>(std::uint64_t{256}).encounteredError(), "overflow");
    check(tryNumericArgument<int>(1.0).encounteredError(), "wrong tag");
    const auto fraction = tryNumericArgument<float>(0.5);
    check(fraction.hasValue() && fraction.value() == 0.5f, "float");
    check(tryNumericArgument<float>(0.1).encounteredError(), "inexact");
    CSchemaRegistry codecs;
    const auto envelope = CTextRuntimeSchemaEnvelope::withClassLayouts();
    CNativeEnvelope source;
    source.m_embedded.m_native = 42;
    const CStoredClassDictionaryCodec stored(decimal_index(), quoted_string());
    for (bool graph_bool : {false, true}) {
        std::ostringstream out;
        if (graph_bool)
            envelope.writeGraph(out, source, codecs);
        else
            envelope.writeTree(out, source, codecs);
        const auto bytes = out.str();
        std::istringstream inspect(bytes);
        auto declaration =
            graph_bool ? envelope.readGraphSchema(inspect) : envelope.readSchema(inspect);
        check(declaration.m_classes.empty(), "native object declared as runtime class");
        auto layouts = envelope.readClassLayouts(inspect);
        check(layouts.size() == 3 && layouts[0].m_name == "Object" &&
                  layouts[1].m_name == "Native Envelope" && layouts[1].m_parent == 0 &&
                  layouts[2].m_name == "Schema Base" && layouts[2].m_parent == 0 &&
                  layouts[2].m_properties.size() == 2 &&
                  layouts[2].m_properties[0].m_name == "Native" &&
                  layouts[2].m_properties[0].m_type.m_tag == "integer" && inspect.peek() == '|',
              "native or embedded layout missing");
        std::istringstream in(bytes + "next");
        if (graph_bool) {
            auto graph = envelope.readGraph(in, codecs, {});
            check(dynamic_cast<CNativeEnvelope&>(graph.root()).m_embedded.m_native == 42,
                  "native-layout graph lost embedded value");
        } else {
            auto root_ptr = envelope.readTree(in, codecs, {});
            check(dynamic_cast<CNativeEnvelope&>(*root_ptr).m_embedded.m_native == 42,
                  "native-layout tree lost embedded value");
        }
        check(in.peek() == 'n', "native-layout envelope extent mismatch");
        const auto original_layout = stored.encode(layouts);
        const auto position = bytes.find(original_layout);
        check(position != std::string::npos, "missing textual layout fixture");
        auto reject_layout = [&](const auto& changed) {
            auto modified = bytes;
            modified.replace(position, original_layout.size(), stored.encode(changed));
            std::istringstream bad(modified);
            if (graph_bool)
                rejects([&] { (void)envelope.readGraph(bad, codecs, {}); });
            else
                rejects([&] { (void)envelope.readTree(bad, codecs, {}); });
        };
        auto mismatch = layouts;
        mismatch[2].m_properties[0].m_type.m_settings[0] = "unsigned";
        reject_layout(mismatch);
        mismatch = layouts;
        std::swap(mismatch[2].m_properties[0], mismatch[2].m_properties[1]);
        reject_layout(mismatch);
        mismatch = layouts;
        mismatch.pop_back(); // Embedded classes must be verified as well as graph nodes.
        reject_layout(mismatch);
        std::istringstream wrong_revision(bytes);
        const auto legacy = CTextRuntimeSchemaEnvelope::mergeFriendly();
        if (graph_bool)
            rejects([&] { (void)legacy.readGraph(wrong_revision, codecs, {}); });
        else
            rejects([&] { (void)legacy.readTree(wrong_revision, codecs, {}); });
    }
    // Runtime installation precedes layout verification, but a mismatched
    // native base must roll back the entire newly installed declaration batch.
    auto runtime_source = environment();
    auto definition_ptr = std::make_unique<CRuntimeDefinedClass>(
        CName{"LayoutLocal", "Layout Local"}, &CBase::GetStaticClassInfo());
    definition_ptr->addRuntimeProperty({"score", "Score"}, integer_type<int>(0, 10));
    const auto& definition =
        runtime_source.knowledge().m_pAssetContext->addClass(std::move(definition_ptr), factory());
    auto original_ptr = definition.create();
    auto& original = dynamic_cast<CBase&>(*original_ptr);
    original.m_pNext = &original;
    definition.property("score").set(original, 7);
    std::ostringstream runtime_out;
    envelope.writeGraph(runtime_out, original, codecs, runtime_source);
    const auto runtime_bytes = runtime_out.str();
    const CSchemaNativeBase bases[] = {{&CBase::GetStaticClassInfo(), factory()}};
    auto runtime_target = environment();
    std::istringstream runtime_in(runtime_bytes);
    auto graph = envelope.readGraph(runtime_in, codecs, bases, runtime_target);
    auto& runtime_root = dynamic_cast<CBase&>(graph.root());
    check(runtime_root.m_pNext == &runtime_root &&
              runtime_root.GetClassInfo().property("score").get<int>(runtime_root) == 7 &&
              runtime_target.knowledge().m_pAssetContext->classes().size() == 1,
          "runtime schema and native layout did not compose");
    std::istringstream runtime_inspect(runtime_bytes);
    (void)envelope.readGraphSchema(runtime_inspect);
    auto runtime_layouts = envelope.readClassLayouts(runtime_inspect);
    const auto runtime_layout_bytes = stored.encode(runtime_layouts);
    const auto runtime_layout_pos = runtime_bytes.find(runtime_layout_bytes);
    check(runtime_layout_pos != std::string::npos && runtime_layouts.size() == 3,
          "missing runtime layout fixture");
    runtime_layouts[1].m_properties[0].m_name = "Changed Native";
    auto mismatch_bytes = runtime_bytes;
    mismatch_bytes.replace(runtime_layout_pos, runtime_layout_bytes.size(),
                           stored.encode(runtime_layouts));
    auto failed_target = environment();
    std::istringstream mismatch_input(mismatch_bytes);
    rejects([&] { (void)envelope.readGraph(mismatch_input, codecs, bases, failed_target); });
    check(failed_target.knowledge().m_pAssetContext->classes().empty(),
          "layout mismatch published runtime class");
    std::istringstream truncated(runtime_bytes.substr(0, runtime_bytes.size() - 1));
    rejects([&] { (void)envelope.readGraph(truncated, codecs, bases, failed_target); });
    check(failed_target.knowledge().m_pAssetContext->classes().empty(),
          "truncated layout document published class");
    CContext tiny;
    tiny.limits().m_maxGraphBytes = 16;
    std::ostringstream bounded;
    rejects([&] { envelope.writeTree(bounded, source, codecs, tiny); });
    check(bounded.str().empty(), "layout envelope published partial document");
    std::ostringstream old_out;
    CTextRuntimeSchemaEnvelope::mergeFriendly().writeTree(old_out, source, codecs);
    std::istringstream old_input(old_out.str());
    rejects([&] { (void)envelope.readTree(old_input, codecs, {}); });
    CContext restricted;
    restricted.policy().m_allowGraphClass = [](const CClassInfo&) { return false; };
    std::ostringstream native_out;
    envelope.writeTree(native_out, source, codecs);
    std::istringstream forbidden(native_out.str());
    rejects([&] { (void)envelope.readTree(forbidden, codecs, {}, restricted); });
}

// Revision 7 uses independently removable tagged metadata, not empty placeholders.
void optional_schema_sections() {
    const CSchemaRegistry codecs;
    const auto exact = CTextRuntimeSchemaEnvelope::withOptionalSchemaSections();
    const auto supplementary =
        exact.withClassLayoutPolicy(TextClassLayoutPolicy::SUPPLEMENTARY)
            .withRuntimeDeclarationPolicy(TextRuntimeDeclarationPolicy::ON_DEMAND);
    rejects([&] { (void)exact.withMetadataEmission(static_cast<TextSchemaEmission>(99)); });
    rejects([&] {
        (void)CTextRuntimeSchemaEnvelope::withSelectedSchema().withMetadataEmission(
            TextSchemaEmission::NONE);
    });
    CBase source;
    source.m_native = 73;
    const CObject* roots[] = {&source};
    for (int mode : {0, 1, 2, 3}) {
        std::ostringstream out;
        switch (mode) {
        case 0:
            exact.writeTree(out, source, codecs);
            break;
        case 1:
            exact.writeGraph(out, source, codecs);
            break;
        case 2:
            exact.writeForest(out, roots, codecs);
            break;
        case 3:
            exact.writeObject(out, source, codecs);
            break;
        }
        const auto bytes = out.str();
        const auto schema_start = bytes.find("schema\n");
        const auto layouts_start = bytes.find("layouts\n");
        const auto payload_start = bytes.find("payload\n");
        check(schema_start == bytes.find('\n') + 1 && schema_start < layouts_start &&
                  layouts_start < payload_start && payload_start < bytes.size(),
              "missing tagged metadata sections");
        const auto prefix = bytes.substr(0, schema_start);
        const auto schema_part = bytes.substr(schema_start, layouts_start - schema_start);
        const auto layout_part = bytes.substr(layouts_start, payload_start - layouts_start);
        const auto payload_part = bytes.substr(payload_start);
        auto read = [&](const auto& envelope, const std::string& document) {
            std::istringstream raw(document + bytes);
            lo6rs::serialization::detail::CLimitedInput limited(raw.rdbuf(),
                                                                document.size() + bytes.size());
            std::istream in(&limited);
            for (int repeat : {0, 1}) {
                (void)repeat;
                switch (mode) {
                case 0: {
                    const auto object_ptr = envelope.readTree(in, codecs, {});
                    check(dynamic_cast<CBase&>(*object_ptr).m_native == 73, "tree value lost");
                    break;
                }
                case 1: {
                    auto graph = envelope.readGraph(in, codecs, {});
                    check(dynamic_cast<CBase&>(graph.root()).m_native == 73, "graph value lost");
                    break;
                }
                case 2: {
                    auto forest = envelope.readForest(in, codecs, {});
                    check(forest.size() == 1 && dynamic_cast<CBase&>(*forest[0]).m_native == 73,
                          "forest value lost");
                    break;
                }
                case 3: {
                    CBase target;
                    envelope.readObject(in, target, codecs, {});
                    check(target.m_native == 73, "direct value lost");
                    break;
                }
                }
            }
            check(in.rdbuf()->sgetc() == EOF, "tagged envelope over/under-read");
        };
        read(exact, bytes);
        read(exact, prefix + layout_part + payload_part);
        read(supplementary, prefix + schema_part + payload_part);
        read(supplementary, prefix + payload_part);
        rejects([&] { read(exact, prefix + payload_part); });
        rejects([&] { read(supplementary, prefix + schema_part + schema_part + payload_part); });
        rejects([&] { read(supplementary, prefix + layout_part + schema_part + payload_part); });
        rejects([&] { read(supplementary, prefix + layout_part + layout_part + payload_part); });
        rejects([&] { read(supplementary, prefix + "unknown\n" + payload_part); });
        rejects([&] { read(supplementary, prefix + schema_part + layout_part); });
        rejects([&] { read(supplementary, prefix + "payloa\n" + payload_part); });
        rejects(
            [&] { read(supplementary, prefix + payload_part.substr(0, payload_part.size() - 1)); });
        std::istringstream inspect(prefix + payload_part);
        switch (mode) {
        case 0:
            check(exact.readSchema(inspect).m_classes.empty(), "unexpected tree schema");
            break;
        case 1:
            check(exact.readGraphSchema(inspect).m_classes.empty(), "unexpected graph schema");
            break;
        case 2:
            check(exact.readForestSchema(inspect).m_classes.empty(), "unexpected forest schema");
            break;
        case 3:
            check(exact.readObjectSchema(inspect).m_classes.empty(), "unexpected direct schema");
            break;
        }
        check(exact.readClassLayouts(inspect).empty() && inspect.peek() == 'p',
              "inspection consumed absent metadata or payload tag");
        auto metadata = [&](std::istream& in, const CContext& c = CContext{}) {
            switch (mode) {
            case 0:
                return exact.inspectTreeMetadata(in, c);
            case 1:
                return exact.inspectGraphMetadata(in, c);
            case 2:
                return exact.inspectForestMetadata(in, c);
            case 3:
                return exact.inspectObjectMetadata(in, c);
            }
            throw std::runtime_error("invalid test mode");
        };
        for (bool schema_bool : {false, true}) {
            for (bool layouts_bool : {false, true}) {
                const auto document = prefix + (schema_bool ? schema_part : "") +
                                      (layouts_bool ? layout_part : "") + payload_part;
                const auto policy = schema_bool
                                        ? (layouts_bool ? TextSchemaEmission::ALL
                                                        : TextSchemaEmission::DECLARATIONS_ONLY)
                                        : (layouts_bool ? TextSchemaEmission::LAYOUTS_ONLY
                                                        : TextSchemaEmission::NONE);
                const auto writer = exact.withMetadataEmission(policy);
                std::ostringstream generated;
                switch (mode) {
                case 0:
                    writer.writeTree(generated, source, codecs);
                    break;
                case 1:
                    writer.writeGraph(generated, source, codecs);
                    break;
                case 2:
                    writer.writeForest(generated, roots, codecs);
                    break;
                case 3:
                    writer.writeObject(generated, source, codecs);
                    break;
                }
                check(generated.str() == document, "emission policy changed retained bytes");
                read(supplementary, generated.str());
                std::istringstream raw(document);
                lo6rs::serialization::detail::CLimitedInput limited(raw.rdbuf(), document.size());
                std::istream input(&limited);
                auto result = metadata(input);
                check(result.m_runtimeDeclarations.has_value() == schema_bool &&
                          result.m_classLayouts.has_value() == layouts_bool && input.peek() == '|',
                      "metadata presence or payload boundary lost");
                if (schema_bool)
                    check(result.m_runtimeDeclarations->m_classes.empty(),
                          "native schema not empty");
                if (layouts_bool)
                    check(result.m_classLayouts->size() == 2, "native layout count lost");
            }
        }
        std::istringstream bad_metadata(prefix + schema_part + schema_part + payload_part);
        rejects([&] { (void)metadata(bad_metadata); });
        CContext tiny;
        tiny.limits().m_maxGraphBytes = prefix.size() + schema_part.size() + layout_part.size();
        std::istringstream over_budget(bytes);
        rejects([&] { (void)metadata(over_budget, tiny); });
        std::istringstream just_metadata(prefix + schema_part + layout_part + "payload\n");
        check(metadata(just_metadata).m_classLayouts.has_value(),
              "inspection tried to decode payload");
        if (mode == 0) {
            auto unknown = prefix + payload_part;
            const auto name = unknown.find("Schema Base");
            check(name != std::string::npos, "missing unknown class fixture");
            unknown.replace(name, std::string_view("Schema Base").size(), "Future Schema");
            std::istringstream denied(unknown);
            rejects([&] { (void)supplementary.readTree(denied, codecs, {}); });
            CContext permissive;
            permissive.policy().m_unknownClasses = UnknownClassPolicy::PRESERVE;
            permissive.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
            std::istringstream recover(unknown);
            auto object_ptr = supplementary.readTree(recover, codecs, {}, permissive);
            check(object_ptr->genericData() &&
                      object_ptr->genericData()->m_unknownClassName == "Future Schema" &&
                      object_ptr->genericData()->m_pUnknownDefinitions->find("Native"),
                  "missing metadata prevented unknown class recovery");
            std::istringstream old(bytes);
            rejects([&] {
                (void)CTextRuntimeSchemaEnvelope::withSelectedSchema().readTree(old, codecs, {});
            });
        }
    }
}

void inspect_schema_presence() {
    const CSchemaRegistry codecs;
    CBase source;
    for (const auto& envelope :
         {CTextRuntimeSchemaEnvelope{}, CTextRuntimeSchemaEnvelope::mergeFriendly(),
          CTextRuntimeSchemaEnvelope::withSelectedSchema()}) {
        std::ostringstream out;
        envelope.writeTree(out, source, codecs);
        std::istringstream input(out.str());
        auto result = envelope.inspectTreeMetadata(input);
        check(result.m_runtimeDeclarations && result.m_runtimeDeclarations->m_classes.empty(),
              "legacy mandatory declarations lost presence");
        const bool has_layouts_bool = out.str().starts_with("LO6T-RUNTIME-6\n");
        check(result.m_classLayouts.has_value() == has_layouts_bool, "legacy layout presence lost");
    }
    const auto envelope = CTextRuntimeSchemaEnvelope::withOptionalSchemaSections();
    std::ostringstream out;
    envelope.writeForest(out, {}, codecs);
    std::istringstream input(out.str());
    auto result = envelope.inspectForestMetadata(input);
    check(result.m_runtimeDeclarations && result.m_runtimeDeclarations->m_classes.empty() &&
              result.m_classLayouts && result.m_classLayouts->empty() && input.peek() == '|',
          "explicit empty forest metadata mistaken for omitted metadata");
    auto writer = environment();
    auto cls_ptr = std::make_unique<CRuntimeDefinedClass>(
        CName{"InspectionClass", "Inspection Class"}, &CBase::GetStaticClassInfo());
    cls_ptr->addRuntimeProperty({"score", "Score"}, integer_type<int>(0, 10));
    const auto& cls = writer.knowledge().m_pAssetContext->addClass(std::move(cls_ptr), factory());
    auto root_ptr = cls.create();
    cls.property("score").set(*root_ptr, 7);
    std::ostringstream runtime_out;
    envelope.writeTree(runtime_out, *root_ptr, codecs, writer);
    auto reader = environment();
    std::istringstream runtime_input(runtime_out.str());
    auto runtime = envelope.inspectTreeMetadata(runtime_input, reader);
    check(runtime.m_runtimeDeclarations && runtime.m_runtimeDeclarations->m_classes.size() == 1 &&
              runtime.m_classLayouts && runtime.m_classLayouts->size() == 3 &&
              reader.knowledge().m_pAssetContext->classes().empty(),
          "inspection installed runtime classes");
    const CSchemaNativeBase bases[] = {{&CBase::GetStaticClassInfo(), factory()}};
    auto supplementary = envelope.withClassLayoutPolicy(TextClassLayoutPolicy::SUPPLEMENTARY)
                             .withRuntimeDeclarationPolicy(TextRuntimeDeclarationPolicy::ON_DEMAND);
    std::istringstream actual(runtime_out.str());
    auto restored_ptr = supplementary.readTree(actual, codecs, bases, reader);
    check(restored_ptr->GetClassInfo().property("score").get<int>(*restored_ptr) == 7 &&
              reader.knowledge().m_pAssetContext->classes().size() == 1,
          "tagged selected declarations failed actual reconstruction");
    const auto bytes = runtime_out.str();
    const auto payload_only =
        bytes.substr(0, bytes.find('\n') + 1) + bytes.substr(bytes.find("payload\n"));
    std::istringstream known(payload_only);
    auto known_ptr = supplementary.readTree(known, codecs, bases, reader);
    check(&known_ptr->GetClassInfo() == &restored_ptr->GetClassInfo(),
          "missing metadata lost known runtime class");
    auto missing = environment();
    std::istringstream unknown(payload_only);
    rejects([&] { (void)supplementary.readTree(unknown, codecs, bases, missing); });
    check(missing.knowledge().m_pAssetContext->classes().empty(),
          "missing metadata synthesized runtime definitions");
}

void supplementary_layout_envelope() {
    CSchemaRegistry codecs;
    const auto exact = CTextRuntimeSchemaEnvelope::withSelectedSchema();
    const auto supplementary = exact.withClassLayoutPolicy(TextClassLayoutPolicy::SUPPLEMENTARY);
    const CStoredClassDictionaryCodec stored(decimal_index(), quoted_string());
    CBase source;
    source.m_native = 73;
    for (bool graph_bool : {false, true}) {
        std::ostringstream out;
        if (graph_bool)
            exact.writeGraph(out, source, codecs);
        else
            exact.writeTree(out, source, codecs);
        const auto bytes = out.str();
        std::istringstream inspect(bytes);
        if (graph_bool)
            (void)exact.readGraphSchema(inspect);
        else
            (void)exact.readSchema(inspect);
        auto layouts = exact.readClassLayouts(inspect);
        const auto original = stored.encode(layouts);
        const auto position = bytes.find(original);
        check(position != std::string::npos && layouts.size() == 2,
              "missing supplementary layout fixture");
        auto replace_layouts = [&](const auto& changed) {
            auto edited = bytes;
            edited.replace(position, original.size(), stored.encode(changed));
            return edited;
        };
        auto read = [&](const auto& envelope, const std::string& edited, const CContext& c) {
            std::istringstream in(edited);
            if (graph_bool) {
                auto graph = envelope.readGraph(in, codecs, {}, c);
                check(dynamic_cast<CBase&>(graph.root()).m_native == 73,
                      "supplementary graph lost native value");
            } else {
                auto root_ptr = envelope.readTree(in, codecs, {}, c);
                check(dynamic_cast<CBase&>(*root_ptr).m_native == 73,
                      "supplementary tree lost native value");
            }
        };
        auto missing = layouts;
        missing.clear();
        read(supplementary, replace_layouts(missing), {});
        rejects([&] { read(exact, replace_layouts(missing), {}); });
        auto extra = layouts;
        extra.push_back({"Unused Unknown Class", 0, {}});
        read(supplementary, replace_layouts(extra), {});
        rejects([&] { read(exact, replace_layouts(extra), {}); });
        auto mismatch = layouts;
        mismatch.back().m_properties.front().m_name = "Changed Native";
        rejects([&] { read(supplementary, replace_layouts(mismatch), {}); });
        CContext denied;
        denied.policy().m_allowGraphClass = [](const CClassInfo&) { return false; };
        rejects([&] { read(supplementary, replace_layouts(missing), denied); });

        auto future = replace_layouts(missing);
        const auto label = future.find("Schema Base", position);
        check(label != std::string::npos, "missing future class fixture");
        future.replace(label, std::string_view("Schema Base").size(), "Future Schema");
        std::istringstream strict(future);
        if (graph_bool)
            rejects([&] { (void)supplementary.readGraph(strict, codecs, {}); });
        else
            rejects([&] { (void)supplementary.readTree(strict, codecs, {}); });
        CContext permissive;
        permissive.policy().m_unknownClasses = UnknownClassPolicy::PRESERVE;
        permissive.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
        auto check_recovered = [](const CObject& object) {
            const auto* data_ptr = object.genericData();
            check(data_ptr && data_ptr->m_unknownClassName == "Future Schema" &&
                      data_ptr->m_pUnknownDefinitions &&
                      data_ptr->m_pUnknownDefinitions->find("Native"),
                  "supplementary envelope did not infer unknown class properties");
        };
        std::istringstream input(future);
        std::ostringstream replay;
        if (graph_bool) {
            auto graph = supplementary.readGraph(input, codecs, {}, permissive);
            check_recovered(graph.root());
            supplementary.writeGraph(replay, graph, codecs, permissive);
            std::istringstream reloaded(replay.str());
            auto round = supplementary.readGraph(reloaded, codecs, {}, permissive);
            check_recovered(round.root());
        } else {
            auto root_ptr = supplementary.readTree(input, codecs, {}, permissive);
            check_recovered(*root_ptr);
            supplementary.writeTree(replay, *root_ptr, codecs, permissive);
            std::istringstream reloaded(replay.str());
            check_recovered(*supplementary.readTree(reloaded, codecs, {}, permissive));
        }
        // An envelope must not synthesize permission for an unknown class when
        // the host only authorizes known classes.
        permissive.policy().m_allowGraphClass = [](const CClassInfo&) { return true; };
        auto read_future = [&] {
            std::istringstream pending(future);
            if (graph_bool)
                (void)supplementary.readGraph(pending, codecs, {}, permissive);
            else
                (void)supplementary.readTree(pending, codecs, {}, permissive);
        };
        rejects(read_future);
        permissive.policy().m_allowUnknownGraphClass =
            [](std::string_view name, const CClassInfo&) { return name == "Future Schema"; };
        read_future();
    }
}

struct CLayoutListener : CObject {
    unsigned m_notifications = 0;
    void receiveEvent(const CEvent& event) override {
        if (const auto* mismatch_ptr = dynamic_cast<const CTextClassLayoutMismatch*>(&event)) {
            check(mismatch_ptr->m_stored.m_name == "Schema Base" &&
                      mismatch_ptr->m_selectedProperties.front().m_name == "Native",
                  "forwarded mismatch event lost evidence");
            ++m_notifications;
        }
    }
    LO6RS_DECLARE_CLASS(CLayoutListener, CObject);
};
LO6RS_BEGIN_CLASS(CLayoutListener, "Layout Listener")
LO6RS_END_CLASS()

void class_layout_mismatch_callback() {
    CSchemaRegistry codecs;
    const auto exact = CTextRuntimeSchemaEnvelope::withSelectedSchema();
    const auto& cls = CBase::GetStaticClassInfo();
    const auto profile = [] {
        return CCompatibilityProfile{
            CName{"old", "Old"}, {{"native", "Old Native"}, {"next", "Next"}}, {}};
    };
    auto writer = environment();
    writer.knowledge().m_pAssetContext->select(cls, profile());
    CBase source;
    source.m_native = 73;
    const auto fresh = [](CompatibilityMode ceiling = CompatibilityMode::TRANSLATED) {
        CContext c;
        c.knowledge().m_pAssetContext =
            memory::make_shared<CAssetContext>(CompatibilityMode::STRICT, ceiling);
        return c;
    };
    for (auto coverage : {TextClassLayoutPolicy::EXACT, TextClassLayoutPolicy::SUPPLEMENTARY}) {
        const auto envelope = exact.withClassLayoutPolicy(coverage);
        unsigned notifications = 0;
        CLayoutListener listener;
        CObject& recipient = listener;
        const auto callback = [&](const CTextClassLayoutMismatch& event, const CContext& active) {
            recipient.receiveEvent(event);
            check(event.GetClassInfo().inspectionOnly() && !event.GetClassInfo().constructible() &&
                      event.GetClassInfo().isA(CEvent::GetStaticClassInfo()),
                  "borrowed mismatch event must remain inspection-only");
            for (const auto* format_ptr :
                 {&default_stream_text(), &default_stream_binary(), &default_stream_wire()}) {
                rejects([&] { (void)format_ptr->encodeObject(event); });
                rejects([&] {
                    std::ostringstream out;
                    format_ptr->writeGraph(out, event);
                });
            }
            ++notifications;
            check(listener.m_notifications == notifications, "listener missed class mismatch");
            check(&event.m_class == &cls && event.m_stored.m_name == "Schema Base" &&
                      event.m_stored.m_properties.front().m_name == "Old Native" &&
                      event.m_selectedProperties.front().m_name == "Native" &&
                      event.m_storedParent == "Object" && event.m_selectedParent == "Object",
                  "wrong class layout mismatch evidence");
            active.transitionCompatibility(CompatibilityMode::TRANSLATED);
            active.selectCompatibility(cls, profile());
            return TextClassLayoutMismatchAction::RECHECK;
        };
        const auto reader = envelope.withClassLayoutMismatchHandler(callback);
        const auto unchanged = [&](const CContext& c) {
            check(c.compatibilityMode() == CompatibilityMode::STRICT && !c.selectedProfile(cls),
                  "failed layout callback published compatibility changes");
        };
        for (bool graph_bool : {false, true}) {
            std::ostringstream out;
            if (graph_bool)
                envelope.writeGraph(out, source, codecs, writer);
            else
                envelope.writeTree(out, source, codecs, writer);
            const auto bytes = out.str();
            const auto read = [&](const auto& selected, const CContext& c,
                                  const std::string& document) {
                std::istringstream in(document);
                if (graph_bool) {
                    auto graph = selected.readGraph(in, codecs, {}, c);
                    check(dynamic_cast<CBase&>(graph.root()).m_native == 73,
                          "callback graph did not translate historical value");
                } else {
                    auto root_ptr = selected.readTree(in, codecs, {}, c);
                    check(dynamic_cast<CBase&>(*root_ptr).m_native == 73,
                          "callback tree did not translate historical value");
                }
            };
            auto target = fresh();
            rejects([&] { read(envelope, target, bytes); });
            unchanged(target);
            const auto before = notifications;
            read(reader, target, bytes);
            check(notifications == before + 1 && target.selectedProfile(cls) &&
                      target.compatibilityMode() == CompatibilityMode::TRANSLATED,
                  "layout callback did not publish exactly one selected shim");
            read(reader, target, bytes);
            check(notifications == before + 1, "matching selected shim notified again");
            auto no_action = fresh();
            const auto ignoring = envelope.withClassLayoutMismatchHandler(
                [](const CTextClassLayoutMismatch&, const CContext&) {
                    return TextClassLayoutMismatchAction::RECHECK;
                });
            rejects([&] { read(ignoring, no_action, bytes); });
            unchanged(no_action);
            auto wrong_shim = fresh();
            const auto wrong_reader = envelope.withClassLayoutMismatchHandler(
                [&](const CTextClassLayoutMismatch&, const CContext& active) {
                    active.transitionCompatibility(CompatibilityMode::TRANSLATED);
                    active.selectCompatibility(
                        cls, CCompatibilityProfile{CName{"wrong", "Wrong"},
                                                   {{"native", "Wrong Native"}, {"next", "Next"}},
                                                   {}});
                    return TextClassLayoutMismatchAction::RECHECK;
                });
            rejects([&] { read(wrong_reader, wrong_shim, bytes); });
            unchanged(wrong_shim);
            auto forbidden = fresh(CompatibilityMode::STRICT);
            rejects([&] { read(reader, forbidden, bytes); });
            unchanged(forbidden);
            auto malformed = bytes;
            const auto value = malformed.rfind("73");
            check(value != std::string::npos, "missing callback failure fixture");
            malformed.replace(value, 2, "bad-integer");
            auto failed = fresh();
            rejects([&] { read(reader, failed, malformed); });
            unchanged(failed);
        }
        // Direct-object bodies and embedded values also consult layout evidence
        // before selecting any field adapters.
        std::ostringstream direct;
        envelope.writeObject(direct, source, codecs, writer);
        auto target = fresh();
        CBase destination;
        std::istringstream in(direct.str());
        reader.readObject(in, destination, codecs, {}, target);
        check(destination.m_native == 73 && target.selectedProfile(cls),
              "direct object did not apply callback shim");
        auto broken_direct = direct.str();
        const auto direct_value = broken_direct.rfind("73");
        check(direct_value != std::string::npos, "missing direct callback rollback fixture");
        broken_direct.replace(direct_value, 2, "bad-integer");
        auto failed_direct = fresh();
        CBase unchanged_destination;
        std::istringstream broken_in(broken_direct);
        rejects([&] {
            reader.readObject(broken_in, unchanged_destination, codecs, {}, failed_direct);
        });
        unchanged(failed_direct);
        check(unchanged_destination.m_native == 9, "failed direct callback changed destination");
        CNativeEnvelope embedded;
        embedded.m_embedded.m_native = 73;
        std::ostringstream embedded_out;
        envelope.writeTree(embedded_out, embedded, codecs, writer);
        auto embedded_target = fresh();
        std::istringstream embedded_in(embedded_out.str());
        auto embedded_ptr = reader.readTree(embedded_in, codecs, {}, embedded_target);
        check(dynamic_cast<CNativeEnvelope&>(*embedded_ptr).m_embedded.m_native == 73,
              "embedded class did not apply callback shim");
    }
    // Explicit advisory mismatch policy does not waive field or class checks.
    std::ostringstream native;
    exact.writeTree(native, source, codecs);
    auto changed = native.str();
    std::istringstream inspection(changed);
    (void)exact.readSchema(inspection);
    auto layouts = exact.readClassLayouts(inspection);
    const CStoredClassDictionaryCodec stored(decimal_index(), quoted_string());
    const auto original = stored.encode(layouts);
    const auto position = changed.find(original);
    check(position != std::string::npos, "missing advisory mismatch fixture");
    layouts.back().m_properties.front().m_name = "Historical Native";
    changed.replace(position, original.size(), stored.encode(layouts));
    unsigned accepts = 0;
    const auto accepting = exact.withClassLayoutMismatchHandler(
        [&](const CTextClassLayoutMismatch& event, const CContext&) {
            ++accepts;
            check(&event.m_class == &cls, "unexpected advisory class");
            return TextClassLayoutMismatchAction::ACCEPT;
        });
    std::istringstream accepted_in(changed);
    check(dynamic_cast<CBase&>(*accepting.readTree(accepted_in, codecs, {})).m_native == 73 &&
              accepts == 1,
          "accepted mismatch was not scoped to one effective class layout");
    const auto rejecting =
        exact.withClassLayoutMismatchHandler([](const CTextClassLayoutMismatch&, const CContext&) {
            return TextClassLayoutMismatchAction::REJECT;
        });
    std::istringstream rejected_in(changed);
    rejects([&] { (void)rejecting.readTree(rejected_in, codecs, {}); });
    const auto advisory =
        accepting.withClassLayoutMismatchPolicy(TextClassLayoutMismatchPolicy::ALLOW_MISMATCH);
    std::istringstream advisory_in(changed);
    check(dynamic_cast<CBase&>(*advisory.readTree(advisory_in, codecs, {})).m_native == 73 &&
              accepts == 1,
          "explicit advisory policy did not bypass callback");
    // Repeated uses of a class and an unrelated stale known layout in a forest.
    CBase second;
    second.m_native = 81;
    const CObject* roots[] = {&source, &second};
    std::ostringstream forest_out;
    exact.writeForest(forest_out, roots, codecs);
    auto forest = forest_out.str();
    std::istringstream forest_inspect(forest);
    (void)exact.readForestSchema(forest_inspect);
    auto forest_layouts = exact.readClassLayouts(forest_inspect);
    const auto forest_original = stored.encode(forest_layouts);
    const auto forest_position = forest.find(forest_original);
    check(forest_position != std::string::npos, "missing callback forest inventory");
    forest_layouts.back().m_properties.front().m_name = "Historical Native";
    forest_layouts.push_back({"Native Envelope", 0, {}});
    forest.replace(forest_position, forest_original.size(), stored.encode(forest_layouts));
    const auto supplementary =
        accepting.withClassLayoutPolicy(TextClassLayoutPolicy::SUPPLEMENTARY);
    std::istringstream forest_in(forest);
    auto loaded = supplementary.readForest(forest_in, codecs, {});
    check(loaded.size() == 2 && dynamic_cast<CBase&>(*loaded[0]).m_native == 73 &&
              dynamic_cast<CBase&>(*loaded[1]).m_native == 81 && accepts == 2,
          "supplementary callback repeated or inspected unused class");
    rejects([&] { (void)CTextRuntimeSchemaEnvelope{}.withClassLayoutMismatchHandler({}); });
    rejects([&] {
        (void)exact.withClassLayoutMismatchPolicy(static_cast<TextClassLayoutMismatchPolicy>(99));
    });
    rejects([&] {
        std::istringstream historical_in([&] {
            std::ostringstream out;
            exact.writeTree(out, source, codecs, writer);
            return out.str();
        }());
        (void)advisory.readTree(historical_in, codecs, {});
    });
}

void on_demand_schema_envelope() {
    CSchemaRegistry codecs;
    const auto exact = CTextRuntimeSchemaEnvelope::withSelectedSchema();
    const auto envelope =
        exact.withClassLayoutPolicy(TextClassLayoutPolicy::SUPPLEMENTARY)
            .withRuntimeDeclarationPolicy(TextRuntimeDeclarationPolicy::ON_DEMAND);
    auto source = environment();
    auto parent_ptr = std::make_unique<CRuntimeDefinedClass>(CName{"DemandParent", "Demand Parent"},
                                                             &CBase::GetStaticClassInfo());
    parent_ptr->addRuntimeProperty({"score", "Score"}, integer_type<int>(0, 10));
    const auto& parent =
        source.knowledge().m_pAssetContext->addClass(std::move(parent_ptr), factory());
    auto child_ptr =
        std::make_unique<CRuntimeDefinedClass>(CName{"DemandChild", "Demand Child"}, &parent);
    child_ptr->addRuntimeProperty({"flag", "Flag"}, boolean_type());
    const auto& child =
        source.knowledge().m_pAssetContext->addClass(std::move(child_ptr), factory());
    auto first_ptr = parent.create();
    auto second_ptr = child.create();
    parent.property("score").set(*first_ptr, 3);
    child.property("score").set(*second_ptr, 7);
    child.property("flag").set(*second_ptr, true);
    const CObject* roots[] = {first_ptr.get(), second_ptr.get()};
    std::ostringstream forest;
    exact.writeForest(forest, roots, codecs, source);
    std::istringstream inspection(forest.str());
    auto declarations = exact.readForestSchema(inspection);
    check(declarations.m_classes.size() == 2, "missing on-demand schema fixture");
    const auto& base = CBase::GetStaticClassInfo();
    const CSchemaNativeBase bases[] = {{&base, factory()}};
    auto extra = declarations.m_classes.front();
    extra.m_programmatic = "UnusedDemand";
    extra.m_human = "Unused Demand";
    extra.m_properties.front().m_type.m_kind = "unavailable.codec";
    declarations.m_classes.push_back(extra);
    auto replace_schema = [&](const std::string& original, const CSchemaDocument& schema,
                              bool forest_bool) {
        std::istringstream input(original);
        if (forest_bool)
            (void)exact.readForestSchema(input);
        else
            (void)exact.readSchema(input);
        const auto remaining = std::string(std::istreambuf_iterator<char>(input), {});
        std::ostringstream edited;
        edited << original.substr(0, original.find('\n') + 1);
        const auto encoded = default_stream_text().encodeObject(schema);
        indented_field()->write(edited, {}, [&](std::ostream& part) { part << encoded; });
        edited << remaining;
        return edited.str();
    };
    const auto edited = replace_schema(forest.str(), declarations, true);
    auto target = environment();
    std::istringstream input(edited);
    auto restored = envelope.readForest(input, codecs, bases, target);
    check(restored.size() == 2 && target.knowledge().m_pAssetContext->classes().size() == 2 &&
              restored[1]->GetClassInfo().parent() == &restored[0]->GetClassInfo() &&
              restored[1]->GetClassInfo().property("score").get<int>(*restored[1]) == 7 &&
              restored[1]->GetClassInfo().property("flag").get<bool>(*restored[1]),
          "on-demand schema failed to reuse selected runtime parent");
    // Known definitions need not be installed again on subsequent reads.
    std::istringstream second_input(edited);
    auto repeated = envelope.readForest(second_input, codecs, bases, target);
    check(&repeated[1]->GetClassInfo() == &restored[1]->GetClassInfo() &&
              target.knowledge().m_pAssetContext->classes().size() == 2,
          "on-demand schema replaced known classes");
    auto failed = environment();
    std::istringstream truncated(edited.substr(0, edited.size() - 1));
    rejects([&] { (void)envelope.readForest(truncated, codecs, bases, failed); });
    check(failed.knowledge().m_pAssetContext->classes().empty(),
          "on-demand failure published classes");
    auto bad_payload = edited;
    const std::string field = "\"Score\" = 7;";
    const auto offset = bad_payload.rfind(field);
    check(offset != std::string::npos, "missing on-demand rollback fixture");
    bad_payload.replace(offset, field.size(), "\"Score\" = 70;");
    bool reached_child_bool = false;
    failed.policy().m_allowGraphClass = [&](const CClassInfo& cls) {
        reached_child_bool |= cls.name().m_programmatic == "DemandChild";
        return true;
    };
    std::istringstream late_failure(bad_payload);
    rejects([&] { (void)envelope.readForest(late_failure, codecs, bases, failed); });
    check(reached_child_bool && failed.knowledge().m_pAssetContext->classes().empty(),
          "on-demand late payload failure published staged classes");
    auto& graph_root = dynamic_cast<CBase&>(*second_ptr);
    graph_root.m_pNext = &graph_root;
    std::ostringstream graph_out;
    exact.writeGraph(graph_out, graph_root, codecs, source);
    auto graph_target = environment();
    std::istringstream graph_input(graph_out.str());
    auto graph = envelope.readGraph(graph_input, codecs, bases, graph_target);
    check(dynamic_cast<CBase&>(graph.root()).m_pNext == &graph.root() &&
              graph.root().GetClassInfo().property("score").get<int>(graph.root()) == 7 &&
              graph_target.knowledge().m_pAssetContext->classes().size() == 2,
          "on-demand schema lost graph identity or runtime class");
    graph_root.m_pNext = nullptr;
    CBase native;
    std::ostringstream native_out;
    exact.writeTree(native_out, native, codecs);
    std::istringstream unused(replace_schema(native_out.str(), declarations, false));
    check(dynamic_cast<CBase*>(envelope.readTree(unused, codecs, {}).get()),
          "unused runtime declarations required installation");
    std::ostringstream child_out;
    exact.writeTree(child_out, *second_ptr, codecs, source);
    auto conflict = environment();
    auto conflicting_parent_ptr =
        std::make_unique<CRuntimeDefinedClass>(CName{"DemandParent", "Demand Parent"}, &base);
    conflicting_parent_ptr->addRuntimeProperty({"score", "Score"}, integer_type<int>(0, 20));
    const auto& conflicting_parent = conflict.knowledge().m_pAssetContext->addClass(
        std::move(conflicting_parent_ptr), factory());
    std::istringstream conflicting(child_out.str());
    rejects([&] { (void)envelope.readTree(conflicting, codecs, bases, conflict); });
    check(conflict.knowledge().m_pAssetContext->classes().size() == 1 &&
              conflict.knowledge().m_pAssetContext->classes().front().get() == &conflicting_parent,
          "on-demand schema changed incompatible authoritative parent");
    auto unknown = declarations;
    unknown.m_classes[1].m_properties.front().m_type.m_kind = "unavailable.codec";
    const auto future = replace_schema(child_out.str(), unknown, false);
    auto translated = environment();
    std::istringstream unavailable(future);
    rejects([&] { (void)envelope.readTree(unavailable, codecs, bases, translated); });
    check(translated.knowledge().m_pAssetContext->classes().empty(),
          "unavailable schema published classes");
    auto permissive = environment(CompatibilityMode::PERMISSIVE);
    permissive.policy().m_unknownPropertyCandidates =
        [](const CUnknownPropertySet&, const CUnknownProperty& property, const CFormat&) {
            if (property.m_name == "Score")
                return memory::Vector<TypePtr>{integer_type<int>()};
            if (property.m_name == "Flag")
                return memory::Vector<TypePtr>{boolean_type()};
            return memory::Vector<TypePtr>{};
        };
    permissive.policy().m_bPromoteUnknownProperties = true;
    std::istringstream recovery(future);
    auto recovered_ptr = envelope.readTree(recovery, codecs, bases, permissive);
    check(recovered_ptr->genericData() &&
              recovered_ptr->genericData()->m_unknownClassName == "Demand Child" &&
              recovered_ptr->genericData()->m_pUnknownDefinitions &&
              recovered_ptr->genericData()->m_pUnknownDefinitions->find("Flag") &&
              recovered_ptr->genericData()->m_pUnknownDefinitions->find("Flag")->m_pSuggestedType &&
              permissive.knowledge().m_pAssetContext->classes().empty(),
          "unavailable portable descriptor did not fall back to unknown class recovery");
    const auto fields = recovered_ptr->genericProperties();
    auto score = std::find_if(fields.begin(), fields.end(),
                              [](const auto& property) { return property.m_key == "Score"; });
    check(score != fields.end() && score->m_pPromoted && score->m_pPromoted->get<int>() == 7,
          "unknown class property inference lost original value");
}

void selected_schema_envelope() {
    CSchemaRegistry codecs;
    const auto envelope = CTextRuntimeSchemaEnvelope::withSelectedSchema();
    auto source = environment();
    auto parent_ptr = std::make_unique<CRuntimeDefinedClass>(
        CName{"SelectedParent", "Selected Parent"}, &CBase::GetStaticClassInfo());
    parent_ptr->addRuntimeProperty({"score", "Score"}, integer_type<int>(0, 10));
    const auto& parent =
        source.knowledge().m_pAssetContext->addClass(std::move(parent_ptr), factory());
    auto child_ptr =
        std::make_unique<CRuntimeDefinedClass>(CName{"SelectedChild", "Selected Child"}, &parent);
    child_ptr->addRuntimeProperty({"flag", "Flag"}, boolean_type());
    const auto& child =
        source.knowledge().m_pAssetContext->addClass(std::move(child_ptr), factory());
    auto root_ptr = child.create();
    child.property("score").set(*root_ptr, 7);
    child.property("flag").set(*root_ptr, true);
    std::ostringstream before;
    envelope.writeTree(before, *root_ptr, codecs, source);
    auto unused_ptr = std::make_unique<CRuntimeDefinedClass>(CName{"Unused", "Unused"},
                                                             &CBase::GetStaticClassInfo());
    unused_ptr->addRuntimeProperty({"items", "Items"}, sequence_type(integer_type<int>()));
    const auto& unused =
        source.knowledge().m_pAssetContext->addClass(std::move(unused_ptr), factory());
    std::ostringstream after;
    envelope.writeTree(after, *root_ptr, codecs, source);
    check(before.str() == after.str(), "unrelated runtime declaration changed document");
    const CSchemaNativeBase bases[] = {{&CBase::GetStaticClassInfo(), factory()}};
    std::istringstream inspect(after.str());
    const auto declaration = envelope.readSchema(inspect);
    check(declaration.m_classes.size() == 2 &&
              declaration.m_classes[0].m_programmatic == "SelectedParent" &&
              declaration.m_classes[1].m_programmatic == "SelectedChild" &&
              declaration.m_classes[1].m_bParentLocal,
          "selected runtime schema lost local ancestor or included unused class");
    check(envelope.readClassLayouts(inspect).size() == 4, "selected layout ancestry lost");
    auto target = environment();
    std::istringstream input(after.str());
    auto restored_ptr = envelope.readTree(input, codecs, bases, target);
    check(target.knowledge().m_pAssetContext->classes().size() == 2 &&
              restored_ptr->GetClassInfo().property("score").get<int>(*restored_ptr) == 7 &&
              restored_ptr->GetClassInfo().property("flag").get<bool>(*restored_ptr),
          "selected schema failed reconstruction");
    std::ostringstream repeat;
    envelope.writeTree(repeat, *restored_ptr, codecs, target);
    check(repeat.str() == after.str(), "selected schema re-export changed bytes");
    std::ostringstream rejected;
    auto unsupported_ptr = unused.create();
    rejects([&] { envelope.writeTree(rejected, *unsupported_ptr, codecs, source); });
    check(rejected.str().empty(), "unsupported selected declaration partially published");
    const auto optional = CTextRuntimeSchemaEnvelope::withOptionalSchemaSections();
    const auto declarations_only =
        optional.withMetadataEmission(TextSchemaEmission::DECLARATIONS_ONLY)
            .withClassLayoutPolicy(TextClassLayoutPolicy::SUPPLEMENTARY);
    std::ostringstream declarations_out;
    declarations_only.writeTree(declarations_out, *root_ptr, codecs, source);
    std::istringstream declarations_inspect(declarations_out.str());
    const auto metadata = declarations_only.inspectTreeMetadata(declarations_inspect);
    check(metadata.m_runtimeDeclarations && metadata.m_runtimeDeclarations->m_classes.size() == 2 &&
              !metadata.m_classLayouts,
          "declaration-only emission lost selected ancestry");
    auto declarations_target = environment();
    std::istringstream declarations_input(declarations_out.str());
    auto declarations_restored_ptr =
        declarations_only.readTree(declarations_input, codecs, bases, declarations_target);
    check(declarations_restored_ptr->GetClassInfo().property("score").get<int>(
              *declarations_restored_ptr) == 7,
          "declaration-only emission failed reconstruction");
    // The selected runtime type has no portable declaration codec, but the
    // application can supply the authoritative definition independently.
    for (auto emission : {TextSchemaEmission::LAYOUTS_ONLY, TextSchemaEmission::NONE}) {
        const auto writer = optional.withMetadataEmission(emission).withClassLayoutPolicy(
            TextClassLayoutPolicy::SUPPLEMENTARY);
        std::ostringstream known_out;
        writer.writeTree(known_out, *unsupported_ptr, codecs, source);
        std::istringstream known_inspect(known_out.str());
        const auto known_metadata = writer.inspectTreeMetadata(known_inspect);
        check(!known_metadata.m_runtimeDeclarations &&
                  known_metadata.m_classLayouts.has_value() ==
                      (emission == TextSchemaEmission::LAYOUTS_ONLY),
              "explicit omission required unsupported portable codec");
        std::istringstream known_input(known_out.str());
        auto known_ptr = writer.readTree(known_input, codecs, bases, source);
        check(&known_ptr->GetClassInfo() == &unused,
              "omitted declaration lost known class identity");
    }

    const auto legacy = CTextRuntimeSchemaEnvelope::withScalarAndBitfieldLayouts();
    rejects([&] { legacy.writeTree(rejected, *root_ptr, codecs, source); });
    check(rejected.str().empty(), "legacy declaration selection changed");
    auto failed = environment();
    std::istringstream truncated(after.str().substr(0, after.str().size() - 1));
    rejects([&] { (void)envelope.readTree(truncated, codecs, bases, failed); });
    check(failed.knowledge().m_pAssetContext->classes().empty(),
          "failed selected schema published classes");
    std::istringstream wrong(after.str());
    rejects([&] { (void)legacy.readTree(wrong, codecs, bases, failed); });
    std::ostringstream empty;
    envelope.writeForest(empty, {}, codecs, source);
    std::istringstream empty_inspect(empty.str());
    check(envelope.readForestSchema(empty_inspect).m_classes.empty() &&
              envelope.readClassLayouts(empty_inspect).empty(),
          "empty forest includes unused definitions");
    std::istringstream empty_input(empty.str());
    check(envelope.readForest(empty_input, codecs, {}).empty(), "empty selected forest rejected");
}

void envelope_document_modes() {
    CSchemaRegistry codecs;
    CBase first, second;
    first.m_native = 17;
    second.m_native = 29;
    const CObject* roots[] = {&first, &second};
    for (const auto& envelope :
         {CTextRuntimeSchemaEnvelope{}, CTextRuntimeSchemaEnvelope::mergeFriendly(),
          CTextRuntimeSchemaEnvelope::withClassLayouts(),
          CTextRuntimeSchemaEnvelope::withExtendedClassLayouts(),
          CTextRuntimeSchemaEnvelope::withScalarAndBitfieldLayouts(),
          CTextRuntimeSchemaEnvelope::withSelectedSchema()}) {
        std::ostringstream forest;
        envelope.writeForest(forest, roots, codecs);
        std::istringstream inspect(forest.str());
        check(envelope.readForestSchema(inspect).m_classes.empty(), "unexpected forest schema");
        std::istringstream in(forest.str() + forest.str());
        for (int i = 0; i < 2; ++i) {
            const auto restored = envelope.readForest(in, codecs, {});
            check(restored.size() == 2 && dynamic_cast<CBase&>(*restored[0]).m_native == 17 &&
                      dynamic_cast<CBase&>(*restored[1]).m_native == 29,
                  "forest roots lost order or value");
        }
        check(in.peek() == EOF, "forest consumed incorrect extent");
        std::ostringstream empty;
        envelope.writeForest(empty, {}, codecs);
        std::istringstream empty_in(empty.str());
        check(envelope.readForest(empty_in, codecs, {}).empty(), "empty forest rejected");
        std::istringstream wrong_mode(forest.str());
        rejects([&] { (void)envelope.readTree(wrong_mode, codecs, {}); });
        const CObject* aliases[] = {&first, &first};
        std::ostringstream rejected;
        rejects([&] { envelope.writeForest(rejected, aliases, codecs); });
        check(rejected.str().empty(), "aliased forest partially written");
        CContext limited;
        limited.limits().m_maxCollection = 1;
        std::istringstream too_many(forest.str());
        rejects([&] { (void)envelope.readForest(too_many, codecs, {}, limited); });

        CNativeEnvelope source, destination;
        source.m_embedded.m_native = 51;
        std::ostringstream direct;
        envelope.writeObject(direct, source, codecs);
        std::istringstream direct_inspect(direct.str());
        check(envelope.readObjectSchema(direct_inspect).m_classes.empty(),
              "unexpected direct schema");
        std::istringstream direct_in(direct.str() + "next");
        envelope.readObject(direct_in, destination, codecs, {});
        check(destination.m_embedded.m_native == 51 && direct_in.peek() == 'n',
              "direct envelope value or extent mismatch");
        std::istringstream wrong_class(direct.str());
        rejects([&] { envelope.readObject(wrong_class, first, codecs, {}); });
        check(first.m_native == 17, "wrong direct class changed destination");
        std::istringstream wrong_direct(forest.str());
        rejects([&] { envelope.readObject(wrong_direct, destination, codecs, {}); });
        destination.m_embedded.m_native = 88;
        std::istringstream truncated(direct.str().substr(0, direct.str().size() - 1));
        rejects([&] { envelope.readObject(truncated, destination, codecs, {}); });
        check(destination.m_embedded.m_native == 88,
              "truncated direct envelope changed destination");
        CContext restricted;
        restricted.policy().m_allowGraphClass = [](const CClassInfo&) { return false; };
        std::istringstream forbidden(direct.str());
        rejects([&] { envelope.readObject(forbidden, destination, codecs, {}, restricted); });
        check(destination.m_embedded.m_native == 88,
              "forbidden direct envelope changed destination");
    }
}

void envelope_modes_rollback() {
    CSchemaRegistry codecs;
    const auto envelope = CTextRuntimeSchemaEnvelope::withClassLayouts();
    auto source = environment();
    auto definition_ptr = std::make_unique<CRuntimeDefinedClass>(
        CName{"ForestLocal", "Forest Local"}, &CBase::GetStaticClassInfo());
    definition_ptr->addRuntimeProperty({"score", "Score"}, integer_type<int>(0, 10));
    const auto& definition =
        source.knowledge().m_pAssetContext->addClass(std::move(definition_ptr), factory());
    auto local_ptr = definition.create();
    definition.property("score").set(*local_ptr, 7);
    CBase native;
    native.m_native = 51;
    const CObject* roots[] = {local_ptr.get(), &native};
    const CSchemaNativeBase bases[] = {{&CBase::GetStaticClassInfo(), factory()}};
    std::ostringstream forest;
    envelope.writeForest(forest, roots, codecs, source);
    auto target = environment();
    std::istringstream forest_in(forest.str());
    auto restored = envelope.readForest(forest_in, codecs, bases, target);
    check(restored.size() == 2 &&
              restored[0]->GetClassInfo().property("score").get<int>(*restored[0]) == 7 &&
              dynamic_cast<CBase&>(*restored[1]).m_native == 51 &&
              target.knowledge().m_pAssetContext->classes().size() == 1,
          "forest did not publish runtime definitions with its roots");
    auto invalid_forest = forest.str();
    const auto forest_value = invalid_forest.rfind("51");
    check(forest_value != std::string::npos, "missing forest value fixture");
    invalid_forest.replace(forest_value, 2, "not_an_integer");
    auto failed = environment();
    std::istringstream bad_forest(invalid_forest);
    rejects([&] { (void)envelope.readForest(bad_forest, codecs, bases, failed); });
    check(failed.knowledge().m_pAssetContext->classes().empty(),
          "failed later forest root published declarations");

    std::ostringstream direct;
    envelope.writeObject(direct, native, codecs, source);
    CBase destination;
    auto direct_target = environment();
    std::istringstream direct_in(direct.str());
    envelope.readObject(direct_in, destination, codecs, bases, direct_target);
    check(destination.m_native == 51 &&
              direct_target.knowledge().m_pAssetContext->classes().size() == 1,
          "direct object did not publish runtime declarations");
    destination.m_native = 77;
    auto invalid_direct = direct.str();
    const auto direct_value = invalid_direct.rfind("51");
    check(direct_value != std::string::npos, "missing direct value fixture");
    invalid_direct.replace(direct_value, 2, "not_an_integer");
    std::istringstream bad_direct(invalid_direct);
    rejects([&] { envelope.readObject(bad_direct, destination, codecs, bases, failed); });
    check(destination.m_native == 77 && failed.knowledge().m_pAssetContext->classes().empty(),
          "invalid direct value published object or declarations");
    auto trailing = direct.str();
    check(trailing.ends_with(".\n"), "missing direct frame terminator");
    trailing.insert(trailing.size() - 2, "  junk\n");
    std::istringstream bad_extent(trailing);
    rejects([&] { envelope.readObject(bad_extent, destination, codecs, bases, failed); });
    check(destination.m_native == 77 && failed.knowledge().m_pAssetContext->classes().empty(),
          "trailing direct payload published object or declarations");
}

struct CExtendedEnvelope : CObject {
    std::uint64_t m_count = 9007199254740993ULL;
    double m_ratio = 0.5;
    int m_choice = 2;
    std::vector<int> m_values = {3};
    int m_plain = 8;
    LO6RS_DECLARE_CLASS(CExtendedEnvelope, CObject);
};
LO6RS_BEGIN_CLASS(CExtendedEnvelope, "Extended Envelope")
LO6RS_PROPERTY_NAMED(m_count, "count", "Count",
                     integer_type<std::uint64_t>(0, 9007199254740995ULL, 9007199254740993ULL));
LO6RS_PROPERTY_NAMED(m_ratio, "ratio", "Ratio", float_type<double>(-1.0, 1.0, 0.5));
LO6RS_PROPERTY_NAMED(m_choice, "choice", "Choice",
                     enum_type<int>({{2, {"zeta", "Zeta"}}, {1, {"alpha", "Alpha"}}}, 2));
LO6RS_PROPERTY_NAMED(m_values, "values", "Values", sequence_type(integer_type<int>(0, 5, 3)));
LO6RS_PROPERTY_NAMED(m_plain, "plain", "Plain", value_type<int>());
LO6RS_END_CLASS()

void extended_layout_envelope() {
    CSchemaRegistry codecs;
    const auto envelope = CTextRuntimeSchemaEnvelope::withExtendedClassLayouts();
    const CStoredClassDictionaryCodec stored(decimal_index(), quoted_string());
    CExtendedEnvelope source;
    std::ostringstream out;
    envelope.writeTree(out, source, codecs);
    const auto bytes = out.str();
    std::istringstream inspect(bytes);
    (void)envelope.readSchema(inspect);
    const auto layouts = envelope.readClassLayouts(inspect);
    check(layouts.size() == 2 && layouts[1].m_properties.size() == 5,
          "missing extended class fields");
    const auto& fields = layouts[1].m_properties;
    check(fields[0].m_type.m_settings ==
              memory::Vector<std::string>{"unsigned", "64", "bounds-default", "0",
                                          "9007199254740995", "9007199254740993"},
          "integer range/default lost exact precision");
    check(fields[1].m_type.m_settings ==
              memory::Vector<std::string>{"ieee754", "64", "bounds-default-bits",
                                          "13830554455654793216", "4607182418800017408",
                                          "4602678819172646912"},
          "floating range/default lost exact bits");
    check(fields[2].m_type.m_settings ==
              memory::Vector<std::string>{"alpha", "zeta", "text-names-default", "zeta", "alpha",
                                          "Alpha", "zeta", "Zeta"},
          "enum names/default missing or not canonical");
    check(fields[3].m_type.m_children[0].m_settings ==
              memory::Vector<std::string>{"signed", "32", "bounds-default", "0", "5", "3"},
          "nested integer constraints missing");
    check(fields[4].m_type.m_settings == memory::Vector<std::string>{"signed", "32", "shape-only"},
          "unrecognized numeric descriptor claimed constraints");
    std::istringstream in(bytes + "next");
    const auto restored_ptr = envelope.readTree(in, codecs, {});
    const auto& restored = dynamic_cast<const CExtendedEnvelope&>(*restored_ptr);
    check(restored.m_count == source.m_count && restored.m_choice == 2 &&
              restored.m_values == source.m_values && in.peek() == 'n',
          "extended tree round trip failed");
    const auto layout_bytes = stored.encode(layouts);
    const auto offset = bytes.find(layout_bytes);
    check(offset != std::string::npos, "missing extended layout bytes");
    auto reject_layout = [&](const auto& changed) {
        auto modified = bytes;
        modified.replace(offset, layout_bytes.size(), stored.encode(changed));
        std::istringstream bad(modified);
        rejects([&] { (void)envelope.readTree(bad, codecs, {}); });
    };
    auto mismatch = layouts;
    mismatch[1].m_properties[0].m_type.m_settings[4] = "9007199254740994";
    reject_layout(mismatch);
    mismatch = layouts;
    mismatch[1].m_properties[1].m_type.m_settings.back() = "0";
    reject_layout(mismatch);
    mismatch = layouts;
    mismatch[1].m_properties[2].m_type.m_settings[5] = "Changed Alpha";
    reject_layout(mismatch); // Not the choice used by the payload.
    mismatch = layouts;
    mismatch[1].m_properties[2].m_type.m_settings[3] = "alpha";
    reject_layout(mismatch);
    mismatch = layouts;
    mismatch[1].m_properties[3].m_type.m_children[0].m_settings.back() = "4";
    reject_layout(mismatch);
    std::ostringstream graph_out;
    envelope.writeGraph(graph_out, source, codecs);
    std::istringstream graph_in(graph_out.str());
    auto graph = envelope.readGraph(graph_in, codecs, {});
    check(dynamic_cast<CExtendedEnvelope&>(graph.root()).m_count == source.m_count,
          "extended graph round trip failed");
    std::istringstream wrong_revision(bytes);
    rejects([&] {
        (void)CTextRuntimeSchemaEnvelope::withClassLayouts().readTree(wrong_revision, codecs, {});
    });
    std::ostringstream legacy;
    CTextRuntimeSchemaEnvelope::withClassLayouts().writeTree(legacy, source, codecs);
    std::istringstream old(legacy.str());
    rejects([&] { (void)envelope.readTree(old, codecs, {}); });
}

class CCustomBooleanType final : public CNativeTypeBase<bool> {
public:
    memory::any defaultValue() const override {
        return true;
    }
};

struct CScalarLayoutEnvelope : CObject {
    bool m_bEnabled = false;
    std::string m_label = "actual";
    CString m_nullable;
    CString m_required = CString("ok");
    std::uint8_t m_flags = 0;
    bool m_bCustom = true;
    LO6RS_DECLARE_CLASS(CScalarLayoutEnvelope, CObject);
};
LO6RS_BEGIN_CLASS(CScalarLayoutEnvelope, "Scalar Layout Envelope")
LO6RS_PROPERTY_NAMED(m_bEnabled, "enabled", "Enabled", boolean_type(true));
LO6RS_PROPERTY_NAMED(m_label, "label", "Label", value_type(std::string("default\nlabel")));
LO6RS_PROPERTY_NAMED(m_nullable, "nullable", "Nullable", cstring_type(24));
LO6RS_PROPERTY_NAMED(m_required, "required", "Required", cstring_type(12, false));
LO6RS_PROPERTY_NAMED(
    m_flags, "flags", "Flags",
    bitfield_type<std::uint8_t>({{{"visible", "Visible"}, 0, 1, boolean_type(true)},
                                 {{"locked", "Locked"}, 1, 1, boolean_type()}}));
LO6RS_PROPERTY_NAMED(m_bCustom, "custom", "Custom", make_type<CCustomBooleanType>());
LO6RS_END_CLASS()

void scalar_layout_envelope() {
    CSchemaRegistry codecs;
    const auto envelope = CTextRuntimeSchemaEnvelope::withScalarAndBitfieldLayouts();
    CScalarLayoutEnvelope source;
    const CStoredClassDictionaryCodec stored(decimal_index(), quoted_string());
    std::ostringstream out;
    envelope.writeTree(out, source, codecs);
    const auto bytes = out.str();
    std::istringstream inspect(bytes);
    (void)envelope.readSchema(inspect);
    const auto layouts = envelope.readClassLayouts(inspect);
    const auto& fields = layouts.at(1).m_properties;
    check(fields.at(0).m_type.m_settings == memory::Vector<std::string>{"default", "true"},
          "missing Boolean default");
    check(fields.at(1).m_type.m_settings ==
              memory::Vector<std::string>{"default", "default\nlabel"},
          "missing exact string default");
    check(fields.at(2).m_type.m_settings ==
              memory::Vector<std::string>{"nullable", "byte-limit-default", "24", "null"},
          "missing nullable C string limit/default");
    check(fields.at(3).m_type.m_settings ==
              memory::Vector<std::string>{"nonnull", "byte-limit-default", "12", "value", ""},
          "missing nonnull C string limit/default");
    const auto& members = fields.at(4).m_type.m_children;
    check(members.at(0).m_settings ==
                  memory::Vector<std::string>{"visible", "0", "1", "text-name", "Visible"} &&
              members.at(1).m_settings.back() == "Locked" &&
              members.at(0).m_children.at(0).m_settings ==
                  memory::Vector<std::string>{"default", "true"} &&
              members.at(1).m_children.at(0).m_settings ==
                  memory::Vector<std::string>{"default", "false"},
          "missing bitfield Text names or contained defaults");
    check(fields.at(5).m_type.m_settings == memory::Vector<std::string>{"shape-only"},
          "custom Boolean descriptor claimed complete defaults");
    std::istringstream in(bytes + "next");
    const auto restored_ptr = envelope.readTree(in, codecs, {});
    const auto& restored = dynamic_cast<const CScalarLayoutEnvelope&>(*restored_ptr);
    check(!restored.m_bEnabled && restored.m_label == "actual" &&
              restored.m_nullable == CString{} && restored.m_required == CString("ok") &&
              restored.m_flags == 0 && restored.m_bCustom && in.peek() == 'n',
          "scalar layout tree round trip failed");
    const auto layout_bytes = stored.encode(layouts);
    const auto offset = bytes.find(layout_bytes);
    check(offset != std::string::npos, "missing scalar layout bytes");
    auto reject_layout = [&](const auto& changed) {
        auto modified = bytes;
        modified.replace(offset, layout_bytes.size(), stored.encode(changed));
        std::istringstream bad(modified);
        rejects([&] { (void)envelope.readTree(bad, codecs, {}); });
    };
    auto mismatch = layouts;
    mismatch[1].m_properties[0].m_type.m_settings.back() = "false";
    reject_layout(mismatch);
    mismatch = layouts;
    mismatch[1].m_properties[1].m_type.m_settings.back() = "other default";
    reject_layout(mismatch);
    mismatch = layouts;
    mismatch[1].m_properties[2].m_type.m_settings[2] = "25";
    reject_layout(mismatch);
    mismatch = layouts;
    mismatch[1].m_properties[4].m_type.m_children[1].m_settings.back() = "Other Locked";
    reject_layout(mismatch);
    mismatch = layouts;
    mismatch[1].m_properties[4].m_type.m_children[0].m_children[0].m_settings.back() = "false";
    reject_layout(mismatch);
    std::ostringstream graph_out;
    envelope.writeGraph(graph_out, source, codecs);
    std::istringstream graph_in(graph_out.str());
    auto graph = envelope.readGraph(graph_in, codecs, {});
    check(dynamic_cast<CScalarLayoutEnvelope&>(graph.root()).m_label == "actual",
          "scalar layout graph round trip failed");
    const auto legacy = CTextRuntimeSchemaEnvelope::withExtendedClassLayouts();
    std::ostringstream old_out;
    legacy.writeTree(old_out, source, codecs);
    std::istringstream old_inspect(old_out.str());
    (void)legacy.readSchema(old_inspect);
    const auto old_fields = legacy.readClassLayouts(old_inspect).at(1).m_properties;
    check(old_fields.at(0).m_type.m_settings.empty() &&
              old_fields.at(1).m_type.m_settings.empty() &&
              old_fields.at(2).m_type.m_settings == memory::Vector<std::string>{"nullable"} &&
              old_fields.at(4).m_type.m_children.at(0).m_settings.size() == 3,
          "revision 4 evidence changed");
    std::istringstream old_in(old_out.str());
    rejects([&] { (void)envelope.readTree(old_in, codecs, {}); });
    std::istringstream new_in(bytes);
    rejects([&] { (void)legacy.readTree(new_in, codecs, {}); });
}

void type_codecs() {
    initialize_self_reflection();
    CSchemaRegistry codecs;
    const TypePtr types[] = {integer_type<std::int8_t>(-10, 10, -5),
                             integer_type<std::uint8_t>(1, 255, 100),
                             integer_type<std::int16_t>(-100, 100, -50),
                             integer_type<std::uint16_t>(1, 1000, 500),
                             integer_type<std::int32_t>(INT32_MIN, INT32_MAX, -1),
                             integer_type<std::uint32_t>(0, UINT32_MAX, UINT32_MAX),
                             integer_type<std::int64_t>(INT64_MIN, INT64_MAX, INT64_MIN),
                             integer_type<std::uint64_t>(0, UINT64_MAX, UINT64_MAX),
                             float_type<float>(-1.5f, 2.5f, 0.125f),
                             float_type<double>(-1.25, 2.25, 0.125),
                             boolean_type(),
                             boolean_type(true),
                             string_type(),
                             value_type(std::string("")),
                             value_type(std::string("literal")),
                             localization::localized_string_type()};
    for (const auto& type_ptr : types) {
        auto record = codecs.capture(*type_ptr);
        auto restored_ptr = codecs.rebuild(record);
        check(type_ptr->equals(*restored_ptr) && restored_ptr->equals(*type_ptr),
              "standard schema codec changed descriptor");
        auto checked = codecs.tryCapture(*type_ptr);
        check(checked.hasValue(), "checked standard schema capture");
        auto rebuilt = codecs.tryRebuild(checked.value());
        check(rebuilt.hasValue() && type_ptr->equals(*rebuilt.value()) &&
                  rebuilt.value()->equals(*type_ptr),
              "checked standard schema rebuild");
    }
    auto malformed = codecs.capture(*integer_type<std::int8_t>());
    malformed.m_arguments[0] = std::uint64_t{255}; // Not the canonical signed representation of -1.
    check(codecs.tryRebuild(malformed).encounteredError(), "checked malformed schema argument");
    rejects([&] { codecs.rebuild(malformed); });
    malformed = codecs.capture(*boolean_type());
    malformed.m_arguments[0] = std::uint64_t{2};
    check(codecs.tryRebuild(malformed).encounteredError(), "checked malformed schema argument");
    rejects([&] { codecs.rebuild(malformed); });
    malformed = codecs.capture(*float_type<float>());
    malformed.m_arguments[2] = 0.1; // Cannot be represented exactly by a float.
    check(codecs.tryRebuild(malformed).encounteredError(), "checked malformed schema argument");
    rejects([&] { codecs.rebuild(malformed); });
    malformed.m_arguments.clear();
    check(codecs.tryRebuild(malformed).encounteredError(), "checked malformed schema argument");
    rejects([&] { codecs.rebuild(malformed); });
    rejects([&] { codecs.capture(*sequence_type(integer_type<int>())); });
    check(codecs.tryCapture(*sequence_type(integer_type<int>())).encounteredError(),
          "checked unsupported descriptor");
    CSchemaType missing;
    missing.m_kind = "unknown";
    check(codecs.tryRebuild(missing).encounteredError(), "checked unknown schema codec");
    auto capture = [](const CType&) -> std::optional<SchemaArguments> { return std::nullopt; };
    auto rebuild = [](const SchemaArguments&, CCallStackDebugContext&) -> CResult<TypedType<int>> {
        return integer_type<int>();
    };
    check(codecs.tryAddType<int>("checked.custom", capture, rebuild).hasValue(),
          "checked codec registration");
    check(codecs.tryAddType<int>("checked.custom", capture, rebuild).encounteredError(),
          "checked duplicate codec");
    check(codecs.tryAddType<int>("", capture, rebuild).encounteredError(),
          "checked empty codec id");
    missing.m_kind = "checked.custom";
    check(codecs.tryRebuild(missing).hasValue(), "checked custom reconstruction");
    auto source = environment();
    CSchemaDocument doc;
    CSchemaClass declaration;
    declaration.m_programmatic = "CheckedLocal";
    declaration.m_human = "Checked Local";
    declaration.m_parent = CBase::GetStaticClassInfo().name().m_programmatic;
    CSchemaProperty property;
    property.m_programmatic = "extra";
    property.m_human = "Extra";
    property.m_type = codecs.capture(*integer_type<int>());
    declaration.m_properties.push_back(property);
    doc.m_classes.push_back(declaration);
    const CSchemaNativeBase trusted{&CBase::GetStaticClassInfo(), factory()};
    doc.m_classes.front().m_properties.front().m_programmatic.clear();
    check(tryInstallRuntimeSchema(doc, source, codecs, {&trusted, 1}).encounteredError(),
          "checked invalid property name");
    check(source.knowledge().m_pAssetContext->classes().empty(), "checked failed batch published");
    doc.m_classes.front().m_properties.front().m_programmatic = "extra";
    check(tryInstallRuntimeSchema(doc, source, codecs, {&trusted, 1}).hasValue(),
          "checked schema install");
    check(source.knowledge().m_pAssetContext->classes().size() == 1, "checked batch missing class");
    auto recovered = tryCaptureRuntimeSchema(*source.knowledge().m_pAssetContext, codecs);
    check(recovered.hasValue() && recovered.value().m_classes.size() == 1,
          "checked schema capture");
    check(tryInstallRuntimeSchema(doc, source, codecs, {&trusted, 1}).encounteredError(),
          "checked duplicate schema install");
    check(source.knowledge().m_pAssetContext->classes().size() == 1,
          "checked duplicate changed inventory");

    CSchemaRegistry ambiguous;
    ambiguous.addType<int>(
        "test.duplicate",
        [](const CType& type) -> std::optional<SchemaArguments> {
            if (type.equals(*integer_type<int>()))
                return SchemaArguments{};
            return std::nullopt;
        },
        [](const SchemaArguments&) { return integer_type<int>(); });
    rejects([&] { ambiguous.capture(*integer_type<int>()); });
    CSchemaRegistry lossy;
    lossy.addType<int>(
        "test.lossy",
        [](const CType& type) -> std::optional<SchemaArguments> {
            if (type.equals(*integer_type<int>()))
                return SchemaArguments{};
            return std::nullopt;
        },
        [](const SchemaArguments&) { return integer_type<int>(0, 10); });
    rejects([&] { lossy.capture(*integer_type<int>()); });
}
void schema_round_trip() {
    auto source = environment();
    auto parent_ptr = std::make_unique<CRuntimeDefinedClass>(CName{"Local", "Local"},
                                                             &CBase::GetStaticClassInfo());
    parent_ptr->addRuntimeProperty({"signed", "Signed"},
                                   integer_type<std::int64_t>(INT64_MIN, INT64_MAX, INT64_MIN));
    parent_ptr->addRuntimeProperty({"unsigned", "Unsigned"},
                                   integer_type<std::uint64_t>(0, UINT64_MAX, UINT64_MAX));
    parent_ptr->addRuntimeProperty({"flag", "Flag"}, boolean_type(true),
                                   PropertyPresentation::NON_EDITABLE);
    parent_ptr->addRuntimeProperty({"text", "Text"}, value_type(std::string("default")));
    const auto& parent =
        source.knowledge().m_pAssetContext->addClass(std::move(parent_ptr), factory());
    auto child_ptr = std::make_unique<CRuntimeDefinedClass>(CName{"Derived", "Derived"}, &parent);
    child_ptr->addRuntimeProperty({"scale", "Scale"}, float_type<double>(-2.0, 3.0, 0.25));
    child_ptr->addRuntimeProperty({"point", "Point"}, point_type(integer_type<int>(-2, 5)));
    const auto& child =
        source.knowledge().m_pAssetContext->addClass(std::move(child_ptr), factory());
    initialize_self_reflection();
    CSchemaRegistry codecs;
    codecs.addType<CPoint2<int>>(
        "test.point",
        [](const CType& type) -> std::optional<SchemaArguments> {
            auto descriptor_ptr = point_type(integer_type<int>(-2, 5));
            if (type.equals(*descriptor_ptr))
                return SchemaArguments{};
            return std::nullopt;
        },
        [](const SchemaArguments& args) {
            if (!args.empty())
                throw CLegacyException("unexpected point arguments");
            return point_type(integer_type<int>(-2, 5));
        });
    const auto schema = capture_runtime_schema(*source.knowledge().m_pAssetContext, codecs);
    check(schema.m_classes.size() == 2, "class inventory lost");
    const auto& text = format<CText>();
    std::stringstream stream;
    write_object(stream, schema, text);
    CSchemaDocument loaded;
    read_object(stream, loaded, text);
    const auto& binary = default_binary_format();
    auto bytes = binary.encodeObject(schema);
    std::istringstream binary_stream(bytes);
    CSchemaDocument loaded_binary;
    binary.readObject(binary_stream, bytes.size(), loaded_binary);
    check(binary.encodeObject(loaded_binary) == bytes, "schema Binary round trip changed bytes");
    // The compiled facade selects physical representations independently of
    // the same portable semantic schema declaration.
    const auto& wire = default_stream_wire();
    auto wire_bytes = wire.encodeObject(schema);
    CSchemaDocument loaded_wire;
    std::istringstream wire_stream(wire_bytes);
    wire.readObjectStrict(wire_stream, wire_bytes.size(), loaded_wire);
    check(binary.encodeObject(loaded_wire) == bytes, "compiled Wire changed schema semantics");
    const CSchemaNativeBase bases[] = {{&CBase::GetStaticClassInfo(), factory()}};
    auto target = environment();
    install_runtime_schema(loaded_binary, target, codecs, bases);
    const auto& restored = *target.knowledge().m_pAssetContext->classes().at(1);
    check(&restored != &child &&
              restored.parent() == target.knowledge().m_pAssetContext->classes().at(0).get(),
          "schema identity lost");
    for (auto prop_ptr : child.properties()) {
        const auto& other = restored.property(prop_ptr->name().m_programmatic);
        check(other.type().equals(prop_ptr->type()) &&
                  other.presentation() == prop_ptr->presentation(),
              "semantic descriptor changed");
    }
    auto object_ptr = restored.create();
    check(restored.property("unsigned").get<std::uint64_t>(*object_ptr) == UINT64_MAX,
          "wide default lost");
    check(restored.property("signed").get<std::int64_t>(*object_ptr) == INT64_MIN,
          "signed default lost");
    auto original_ptr = child.create();
    child.property("scale").set(*original_ptr, 2.5);
    std::stringstream object_stream;
    write_tree(object_stream, *original_ptr, text, source);
    auto restored_ptr = read_tree(object_stream, text, target);
    check(&restored_ptr->GetClassInfo() == &restored &&
              restored.property("scale").get<double>(*restored_ptr) == 2.5,
          "reconstructed schema could not load instance");
    check(binary.encodeObject(
              capture_runtime_schema(*target.knowledge().m_pAssetContext, codecs)) == bytes,
          "re-export changed schema");
    // A fixed Text envelope supplies portable runtime declarations before a
    // dependent object tree. No physical format switch or hidden installation.
    const CTextRuntimeSchemaEnvelope envelope;
    std::ostringstream envelope_out;
    envelope.writeTree(envelope_out, *original_ptr, codecs, source);
    const auto envelope_bytes = envelope_out.str();
    check(envelope_bytes.starts_with("LO6T-RUNTIME-1\n") &&
              envelope_bytes.find("Derived") != std::string::npos,
          "Text schema envelope missing readable declarations");
    std::istringstream inspect_input(envelope_bytes);
    const auto inspected = envelope.readSchema(inspect_input);
    check(binary.encodeObject(inspected) == bytes, "Text schema inspection changed schema");
    auto envelope_target = environment();
    std::istringstream envelope_input(envelope_bytes + "following");
    auto envelope_root = envelope.readTree(envelope_input, codecs, bases, envelope_target);
    check(envelope_input.peek() == 'f' &&
              envelope_target.knowledge().m_pAssetContext->classes().size() == 2 &&
              envelope_root->GetClassInfo().property("scale").get<double>(*envelope_root) == 2.5,
          "Text envelope schema did not drive reconstruction");
    auto failed_target = environment();
    std::istringstream damaged(envelope_bytes.substr(0, envelope_bytes.size() - 2));
    rejects([&] { (void)envelope.readTree(damaged, codecs, bases, failed_target); });
    check(failed_target.knowledge().m_pAssetContext->classes().empty(),
          "failed Text envelope leaked schema");
    auto corrupt_payload = envelope_bytes;
    const auto last_brace = corrupt_payload.rfind('}');
    check(last_brace != std::string::npos, "missing Text payload body");
    corrupt_payload[last_brace] = ']'; // Same extent: fail after schema installation.
    std::istringstream invalid_body(corrupt_payload);
    rejects([&] { (void)envelope.readTree(invalid_body, codecs, bases, failed_target); });
    check(failed_target.knowledge().m_pAssetContext->classes().empty(),
          "invalid Text payload leaked schema");
    std::istringstream strict_input(envelope_bytes);
    rejects([&] {
        (void)envelope.readTree(strict_input, codecs, bases,
                                environment(CompatibilityMode::STRICT));
    });
    std::istringstream untrusted(envelope_bytes);
    rejects([&] { (void)envelope.readTree(untrusted, codecs, {}, failed_target); });
    check(failed_target.knowledge().m_pAssetContext->classes().empty(),
          "unauthorized Text schema installed");
    std::istringstream wrong_header("LO6T-RUNTIME-2\n");
    rejects([&] { (void)envelope.readSchema(wrong_header); });
    CContext tiny = source;
    tiny.limits().m_maxGraphBytes = 10;
    std::ostringstream rejected_out;
    rejects([&] { envelope.writeTree(rejected_out, *original_ptr, codecs, tiny); });
    check(rejected_out.str().empty(), "failed Text envelope published bytes");
    // Merge-friendly framing permits manual edits without correcting byte counts.
    const auto editable = CTextRuntimeSchemaEnvelope::mergeFriendly();
    std::ostringstream editable_out;
    editable.writeTree(editable_out, *original_ptr, codecs, source);
    const auto editable_bytes = editable_out.str();
    check(editable_bytes.starts_with("LO6T-RUNTIME-2\n|\n  ") &&
              editable_bytes.find("\n.\n|\n") != std::string::npos,
          "editable envelope framing missing");
    std::istringstream editable_inspect(editable_bytes);
    check(binary.encodeObject(editable.readSchema(editable_inspect)) == bytes &&
              editable_inspect.peek() == '|',
          "editable schema inspection extent");
    auto edited = editable_bytes;
    const auto scale_pos = edited.rfind("2.5");
    check(scale_pos != std::string::npos, "editable scalar fixture missing");
    auto outside_range = edited;
    outside_range.replace(scale_pos, 3, "123.75");
    auto outside_target = environment();
    std::istringstream outside_input(outside_range);
    rejects([&] { (void)editable.readTree(outside_input, codecs, bases, outside_target); });
    check(outside_target.knowledge().m_pAssetContext->classes().empty(),
          "out-of-range edit leaked schema");
    edited.replace(scale_pos, 3, "2.75");
    auto edited_target = environment();
    std::istringstream edited_input(edited + "following");
    const auto edited_root = editable.readTree(edited_input, codecs, bases, edited_target);
    check(edited_input.peek() == 'f' &&
              edited_target.knowledge().m_pAssetContext->classes().size() == 2 &&
              edited_root->GetClassInfo().property("scale").get<double>(*edited_root) == 2.75,
          "manual length-changing edit failed");
    auto editable_failed = environment();
    auto invalid_edit = edited;
    const auto editable_brace = invalid_edit.rfind('}');
    check(editable_brace != std::string::npos, "editable body missing");
    invalid_edit[editable_brace] = ']';
    std::istringstream invalid_edit_input(invalid_edit);
    rejects([&] { (void)editable.readTree(invalid_edit_input, codecs, bases, editable_failed); });
    check(editable_failed.knowledge().m_pAssetContext->classes().empty(),
          "editable payload leaked schema");
    std::istringstream truncated_edit(edited.substr(0, edited.size() - 1));
    rejects([&] { (void)editable.readTree(truncated_edit, codecs, bases, editable_failed); });
    check(editable_failed.knowledge().m_pAssetContext->classes().empty(),
          "truncated editable payload leaked schema");
    std::istringstream old_profile(editable_bytes), new_profile(envelope_bytes);
    rejects([&] { (void)envelope.readSchema(old_profile); });
    rejects([&] { (void)editable.readSchema(new_profile); });
    std::ostringstream tiny_edit;
    rejects([&] { editable.writeTree(tiny_edit, *original_ptr, codecs, tiny); });
    check(tiny_edit.str().empty(), "failed editable envelope published bytes");
    // A graph mode preserves cycles and must be explicitly selected.
    auto graph_source_ptr = child.create();
    auto& graph_source = dynamic_cast<CBase&>(*graph_source_ptr);
    graph_source.m_pNext = &graph_source;
    child.property("scale").set(graph_source, 2.5);
    for (const auto& graph_envelope : {envelope, editable}) {
        std::ostringstream graph_out;
        graph_envelope.writeGraph(graph_out, graph_source, codecs, source);
        auto graph_bytes = graph_out.str();
        std::istringstream graph_inspect(graph_bytes);
        check(binary.encodeObject(graph_envelope.readGraphSchema(graph_inspect)) == bytes,
              "graph schema inspection lost declarations");
        auto graph_target = environment();
        std::istringstream graph_input(graph_bytes + "following");
        auto graph = graph_envelope.readGraph(graph_input, codecs, bases, graph_target);
        auto& graph_root = dynamic_cast<CBase&>(graph.root());
        check(graph.size() == 1 && graph_root.m_pNext == &graph_root &&
                  graph_root.GetClassInfo().property("scale").get<double>(graph_root) == 2.5 &&
                  graph_input.peek() == 'f',
              "Text runtime graph lost cycle or extent");
        std::ostringstream graph_reexport;
        graph_envelope.writeGraph(graph_reexport, graph, codecs, graph_target);
        check(graph_reexport.str() == graph_bytes, "Text runtime graph re-export changed bytes");
        auto graph_failed = environment();
        std::istringstream tree_mode(graph_bytes);
        rejects([&] { (void)graph_envelope.readTree(tree_mode, codecs, bases, graph_failed); });
        std::istringstream truncated_graph(graph_bytes.substr(0, graph_bytes.size() - 1));
        rejects(
            [&] { (void)graph_envelope.readGraph(truncated_graph, codecs, bases, graph_failed); });
        auto invalid_graph = graph_bytes;
        const auto graph_brace = invalid_graph.rfind('}');
        check(graph_brace != std::string::npos, "missing graph payload body");
        invalid_graph[graph_brace] = ']';
        std::istringstream invalid_graph_input(invalid_graph);
        rejects([&] {
            (void)graph_envelope.readGraph(invalid_graph_input, codecs, bases, graph_failed);
        });
        check(graph_failed.knowledge().m_pAssetContext->classes().empty(),
              "failed graph leaked schema");
    }
    std::istringstream graph_wrong_mode(editable_bytes);
    rejects([&] { (void)editable.readGraph(graph_wrong_mode, codecs, bases, failed_target); });
    check(failed_target.knowledge().m_pAssetContext->classes().empty(),
          "wrong graph mode leaked schema");
    // Failure after the first valid class must not publish any class in the batch.
    auto malformed = loaded;
    malformed.m_classes.at(1).m_properties.at(0).m_type.m_kind = "unknown.codec";
    auto rejected = environment();
    rejects([&] { install_runtime_schema(malformed, rejected, codecs, bases); });
    check(rejected.knowledge().m_pAssetContext->classes().empty(),
          "invalid schema partially published");
    rejects([&] { install_runtime_schema(loaded, rejected, codecs, {}); });
    rejects([&] {
        install_runtime_schema(loaded, environment(CompatibilityMode::STRICT), codecs, bases);
    });
    CContext frozen;
    frozen.knowledge().m_pAssetContext = rejected.knowledge().m_pAssetContext->freeze();
    rejects([&] { install_runtime_schema(loaded, frozen, codecs, bases); });
    rejects([&] { install_runtime_schema(loaded, target, codecs, bases); });
    check(target.knowledge().m_pAssetContext->classes().size() == 2,
          "duplicate damaged existing classes");
    malformed = loaded;
    malformed.m_version = 2;
    rejects([&] { install_runtime_schema(malformed, rejected, codecs, bases); });
    malformed = loaded;
    malformed.m_classes.at(0).m_properties.at(1).m_type.m_arguments.at(2) =
        std::string("not a word");
    rejects([&] { install_runtime_schema(malformed, rejected, codecs, bases); });
    check(rejected.knowledge().m_pAssetContext->classes().empty(),
          "malformed argument changed target");
    malformed = loaded;
    malformed.m_classes.at(1).m_parent = "Derived";
    rejects([&] { install_runtime_schema(malformed, rejected, codecs, bases); });
    malformed = loaded;
    malformed.m_classes.at(0).m_programmatic = "CBase";
    rejects([&] { install_runtime_schema(malformed, rejected, codecs, bases); });
    malformed = loaded;
    malformed.m_classes.at(0).m_human = "Schema Class";
    rejects([&] { install_runtime_schema(malformed, rejected, codecs, bases); });
    // A file header can introduce a schema before its dependent payload.
    // Test a caught failure first: an enclosing successful read must not
    // accidentally publish the first class of a rejected schema batch.
    auto bad_batch = loaded;
    bad_batch.m_classes.at(1).m_properties.at(0).m_type.m_kind = "unknown.codec";
    std::istringstream outer;
    read_asset_document(outer, rejected, [&](std::istream&, const CContext& active) {
        rejects([&] { install_runtime_schema(bad_batch, active, codecs, bases); });
        check(active.contextualClasses().empty(), "partial nested schema became visible");
    });
    check(rejected.knowledge().m_pAssetContext->classes().empty(),
          "nested schema failure leaked state");

    const auto payload = object_stream.str();
    const std::string document = "2" + bytes + payload;
    CContext from_header;
    from_header.knowledge().m_pAssetContext = memory::make_shared<CAssetContext>(
        CompatibilityMode::STRICT, CompatibilityMode::TRANSLATED);
    auto read_header = [&](std::istream& in, const CContext& active) {
        check(in.get() == '2', "invalid header version");
        active.transitionCompatibility(CompatibilityMode::TRANSLATED);
        CSchemaDocument header_schema;
        binary.readObject(in, bytes.size(), header_schema, active);
        // Copies made before installation must see the complete batch too.
        const auto earlier = active;
        install_runtime_schema(header_schema, active, codecs, bases);
        check(earlier.contextualClasses().size() == 2, "active context copy lost schema batch");
        check(from_header.knowledge().m_pAssetContext->classes().empty(),
              "schema published before outer commit");
        check(from_header.knowledge().m_pAssetContext->mode() == CompatibilityMode::STRICT,
              "mode published prematurely");
        rejects([&] { install_runtime_schema(header_schema, active, codecs, bases); });
        check(earlier.contextualClasses().size() == 2, "failed second batch damaged first batch");
        return read_tree(in, text, earlier);
    };
    std::istringstream truncated(document.substr(0, document.size() - 2));
    rejects([&] { read_asset_document(truncated, from_header, read_header); });
    check(from_header.knowledge().m_pAssetContext->classes().empty() &&
              from_header.knowledge().m_pAssetContext->mode() == CompatibilityMode::STRICT,
          "failed payload published header schema or mode");
    std::istringstream complete(document);
    auto header_object_ptr = read_asset_document(complete, from_header, read_header);
    check(from_header.knowledge().m_pAssetContext->classes().size() == 2 &&
              from_header.knowledge().m_pAssetContext->mode() == CompatibilityMode::TRANSLATED,
          "successful header and payload did not commit together");
    const auto& header_class = *from_header.knowledge().m_pAssetContext->classes().at(1);
    check(&header_object_ptr->GetClassInfo() == &header_class &&
              header_class.property("scale").get<double>(*header_object_ptr) == 2.5,
          "header schema did not drive actual payload reconstruction");
    // A read-start policy may install the same declarations without starting
    // another outer transaction or recursively invoking the prepare callback.
    auto prepared = environment();
    int prepare_calls = 0;
    prepared.policy().m_prepareAssetRead = [&](const CContext& active) {
        ++prepare_calls;
        install_runtime_schema(loaded, active, codecs, bases);
    };
    std::istringstream prepared_input(payload);
    auto prepared_ptr = read_tree(prepared_input, text, prepared);
    check(prepare_calls == 1 && prepared.knowledge().m_pAssetContext->classes().size() == 2 &&
              &prepared_ptr->GetClassInfo() ==
                  prepared.knowledge().m_pAssetContext->classes().back().get(),
          "schema installation during preparation failed");

    // A later failed batch must preserve unrelated previously staged classes.
    auto existing = environment();
    std::istringstream existing_input;
    read_asset_document(existing_input, existing, [&](std::istream&, const CContext& active) {
        auto unrelated_ptr = std::make_unique<CRuntimeDefinedClass>(CName{"Unrelated", "Unrelated"},
                                                                    &CBase::GetStaticClassInfo());
        const auto& unrelated = active.addCompatibilityClass(std::move(unrelated_ptr), factory());
        auto copy = active;
        rejects([&] { install_runtime_schema(bad_batch, active, codecs, bases); });
        check(copy.contextualClasses().size() == 1 &&
                  copy.contextualClasses().front().get() == &unrelated,
              "failed batch discarded unrelated staged definitions");
        install_runtime_schema(loaded, active, codecs, bases);
        check(copy.contextualClasses().size() == 3 &&
                  copy.contextualClasses().front().get() == &unrelated,
              "successful batch replaced unrelated staged definitions");
    });
    check(existing.knowledge().m_pAssetContext->classes().size() == 3,
          "unrelated class not committed");
    std::istringstream frozen_input;
    read_asset_document(frozen_input, frozen, [&](std::istream&, const CContext& active) {
        rejects([&] { install_runtime_schema(loaded, active, codecs, bases); });
    });
    check(frozen.knowledge().m_pAssetContext->classes().empty(),
          "nested install bypassed frozen policy");

    malformed = loaded;
    malformed.m_classes.at(0).m_properties.at(1).m_type.m_arguments.at(1) = std::uint64_t{0};
    rejects([&] { install_runtime_schema(malformed, rejected, codecs, bases); });
    auto limited = rejected;
    limited.limits().m_maxCollection = 4;
    rejects([&] { install_runtime_schema(loaded, limited, codecs, bases); });
    limited = rejected;
    limited.limits().m_maxDepth = 1;
    rejects([&] { install_runtime_schema(loaded, limited, codecs, bases); });
    limited = rejected;
    limited.limits().m_maxString = 3;
    rejects([&] { install_runtime_schema(loaded, limited, codecs, bases); });
    CSchemaRegistry builtin_only;
    rejects([&] { install_runtime_schema(loaded, rejected, builtin_only, bases); });
    rejects([&] { capture_runtime_schema(*source.knowledge().m_pAssetContext, builtin_only); });
    rejects([&] {
        codecs.addType<int>(
            "i32", [](const CType&) -> std::optional<SchemaArguments> { return {}; },
            [](const SchemaArguments&) { return integer_type<int>(); });
    });
    check(rejected.knowledge().m_pAssetContext->classes().empty(),
          "rejected schemas published definitions");
    auto retained_ptr = restored.create();
    target.knowledge().m_pAssetContext.reset();
    check(&retained_ptr->GetClassInfo() == &restored, "reconstructed definition expired early");
}
} // namespace
int main() try {
    type_codecs();
    native_layout_envelope();
    supplementary_layout_envelope();
    optional_schema_sections();
    inspect_schema_presence();
    class_layout_mismatch_callback();
    on_demand_schema_envelope();
    selected_schema_envelope();
    envelope_document_modes();
    envelope_modes_rollback();
    extended_layout_envelope();
    scalar_layout_envelope();
    schema_round_trip();
    std::cout << "schema definitions PASS\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
