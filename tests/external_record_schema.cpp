#include <lo6rs/serialization/external_record_schema.hpp>
#include <lo6rs/stream/numeric.hpp>
#include <iostream>
#include <sstream>
#include <source_location>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool condition, std::source_location where = std::source_location::current()) {
    if (!condition)
        throw std::runtime_error("external record schema check failed at line " +
                                 std::to_string(where.line()));
}
template <class Action> void rejects(Action action) {
    try {
        action();
    } catch (const CLegacyException&) {
        return;
    }
    throw std::runtime_error("expected external schema rejection");
}
class CNonseekableInput : public std::stringbuf {
public:
    explicit CNonseekableInput(std::string bytes) : std::stringbuf(std::move(bytes)) {}

private:
    pos_type seekoff(off_type, std::ios_base::seekdir, std::ios_base::openmode) override {
        return pos_type(off_type(-1));
    }
    pos_type seekpos(pos_type, std::ios_base::openmode) override {
        return pos_type(off_type(-1));
    }
};
struct CBase : CObject {
    int m_x = 3, m_hidden = 99;
    LO6RS_DECLARE_CLASS(CBase, CObject);
};
LO6RS_BEGIN_CLASS(CBase, "Base")
LO6RS_PROPERTY(m_x, "X", integer_type<int>(0, 100));
LO6RS_PROPERTY(m_hidden, "Hidden", integer_type<int>());
LO6RS_PROFILE("shared", "Shared", {{"m_x", "Horizontal"}});
LO6RS_END_CLASS()
struct CAsset : CBase {
    int m_y = 4, m_z = 5;
    LO6RS_DECLARE_CLASS(CAsset, CBase);
};
LO6RS_BEGIN_CLASS(CAsset, "Asset")
LO6RS_PROPERTY(m_y, "Y", integer_type<int>(0, 100));
LO6RS_PROPERTY(m_z, "Z", integer_type<int>(0, 100));
LO6RS_PROFILE("first", "First", {{"m_y", "Vertical"}});
LO6RS_PROFILE("second", "Second", {{"m_z", "Depth"}});
LO6RS_END_CLASS()
auto small() {
    return record_integer<int>(fixed_width_integer(1, StreamByteOrder::BIG_ENDIAN_ORDER));
}
void exercise(bool asset) {
    const auto& cls = CAsset::GetStaticClassInfo();
    CContext first, second;
    if (asset) {
        first.knowledge().m_pAssetContext =
            memory::make_shared<CAssetContext>(CompatibilityMode::PERMISSIVE);
        second.knowledge().m_pAssetContext =
            memory::make_shared<CAssetContext>(CompatibilityMode::PERMISSIVE);
    }
    first.select(CBase::GetStaticClassInfo(), "shared");
    first.select(cls, "first");
    second.select(CBase::GetStaticClassInfo(), "shared");
    second.select(cls, "second");
    CReflectedRecordLayout first_layout(cls, first), second_layout(cls, second);
    first_layout.value("Vertical", small()).value("Horizontal", small());
    second_layout.value("Horizontal", small()).value("Depth", small());
    const CExternalRecordSchemaKey first_key{"game-a/asset", std::string("\x00\x01", 2)};
    const CExternalRecordSchemaKey second_key{"game-b/asset", first_key.m_selector};
    const std::string first_description = "ordered-schema-v1:Vertical:i8,Horizontal:i8";
    const std::string second_description = "ordered-schema-v1:Horizontal:i8,Depth:i8";
    const auto digest_ptr = crc32_digest();
    const CExternalRecordSchemaVerification evidence{
        digest_ptr, make_digest_evidence(*digest_ptr, first_description)};
    int calls = 0;
    CExternalRecordSchemaProvider provider =
        [&](const auto& key) -> std::optional<CExternalRecordSchema> {
        ++calls;
        if (key == first_key)
            return CExternalRecordSchema{key, first_description, first_layout.prepare()};
        if (key == second_key)
            return CExternalRecordSchema{key, second_description, second_layout.prepare()};
        return std::nullopt;
    };
    auto plan_ptr = prepare_external_record_schema(first_key, cls, provider, evidence, first);
    check(calls == 1);
    CAsset target;
    auto builder_ptr = memory::make_shared<CReflectedRecordLayout>(first_layout);
    auto alias_provider = [&](const auto& key) -> std::optional<CExternalRecordSchema> {
        return CExternalRecordSchema{key, first_description, builder_ptr};
    };
    auto snapshot_ptr =
        prepare_external_record_schema(first_key, cls, alias_provider, evidence, first);
    builder_ptr->checkValues([](const auto&) { throw CLegacyException("changed builder"); });
    check(snapshot_ptr->encodeObject(target, first) == std::string("\x04\x03", 2));
    rejects([&] { builder_ptr->encodeObject(target, first); });
    target.m_hidden = -7;
    target.m_z = 33;
    std::istringstream input(std::string("\x0c\x07!", 3));
    plan_ptr->readObject(input, 2, target, first);
    check(target.m_x == 7 && target.m_y == 12 && target.m_z == 33 && target.m_hidden == -7);
    check(input.get() == '!');
    check(plan_ptr->encodeObject(target, first) == std::string("\x0c\x07", 2));
    check(calls == 1);
    std::istringstream wrong(std::string("\x0c\x07", 2));
    rejects([&] { plan_ptr->readObject(wrong, 2, target, second); });
    check(wrong.tellg() == std::streampos(0));
    check(target.m_x == 7 && target.m_y == 12 && target.m_z == 33 && target.m_hidden == -7);
    auto second_ptr =
        prepare_external_record_schema(second_key, cls, provider, std::nullopt, second);
    check(second_ptr->encodeObject(target, second) == std::string("\x07\x21", 2));
    // The application chooses the schema scope and parses the physical header;
    // the provider is called once for that explicit key, before the body.
    CNonseekableInput buffer(second_key.m_selector + std::string("\x09\x16!", 3));
    std::istream sequential(&buffer);
    std::string selector(2, '\0');
    sequential.read(selector.data(), 2);
    check(static_cast<bool>(sequential));
    auto selected_ptr = prepare_external_record_schema({second_key.m_scope, selector}, cls,
                                                       provider, std::nullopt, second);
    CAsset other;
    other.m_y = 42;
    other.m_hidden = -9;
    selected_ptr->readObject(sequential, 2, other, second);
    check(other.m_x == 9 && other.m_z == 22 && other.m_y == 42 && other.m_hidden == -9);
    check(sequential.get() == '!');
    rejects([&] { prepare_external_record_schema(second_key, cls, provider, evidence, second); });
    rejects(
        [&] { prepare_external_record_schema({"missing", "1"}, cls, provider, evidence, first); });
    auto wrong_algorithm = evidence;
    wrong_algorithm.m_evidence.m_algorithm = "other";
    const auto before = calls;
    rejects(
        [&] { prepare_external_record_schema(first_key, cls, provider, wrong_algorithm, first); });
    check(calls == before);
    rejects([&] { prepare_external_record_schema({"", "1"}, cls, provider, evidence, first); });
    rejects([&] { prepare_external_record_schema(first_key, cls, {}, evidence, first); });
    auto no_algorithm = evidence;
    no_algorithm.m_pDigest.reset();
    rejects([&] { prepare_external_record_schema(first_key, cls, provider, no_algorithm, first); });
    CContext limited = first;
    limited.limits().m_maxBlobBytes = first_description.size() - 1;
    rejects([&] { prepare_external_record_schema(first_key, cls, provider, evidence, limited); });
    limited = first;
    limited.limits().m_maxGraphBytes = first_description.size() - 1;
    rejects([&] { prepare_external_record_schema(first_key, cls, provider, evidence, limited); });
    limited = first;
    limited.limits().m_maxString = 1;
    const auto before_limit = calls;
    rejects([&] { prepare_external_record_schema(first_key, cls, provider, evidence, limited); });
    check(calls == before_limit);
    auto invalid_candidate = [&](const auto& key) -> std::optional<CExternalRecordSchema> {
        return CExternalRecordSchema{key, first_description, {}};
    };
    rejects([&] {
        prepare_external_record_schema(first_key, cls, invalid_candidate, evidence, first);
    });
    auto wrong_key = [&](const auto&) -> std::optional<CExternalRecordSchema> {
        return CExternalRecordSchema{second_key, first_description, first_layout.prepare()};
    };
    rejects([&] { prepare_external_record_schema(first_key, cls, wrong_key, evidence, first); });
    auto wrong_plan = [&](const auto& key) -> std::optional<CExternalRecordSchema> {
        return CExternalRecordSchema{key, first_description, second_layout.prepare()};
    };
    rejects([&] { prepare_external_record_schema(first_key, cls, wrong_plan, evidence, first); });
    rejects([&] {
        prepare_external_record_schema(first_key, CBase::GetStaticClassInfo(), provider, evidence,
                                       first);
    });
    auto incomplete_ptr = memory::make_shared<CReflectedRecordLayout>(cls, first);
    auto incomplete = [&](const auto& key) -> std::optional<CExternalRecordSchema> {
        return CExternalRecordSchema{key, first_description, incomplete_ptr};
    };
    rejects([&] { prepare_external_record_schema(first_key, cls, incomplete, evidence, first); });
    auto empty_description = [&](const auto& key) -> std::optional<CExternalRecordSchema> {
        return CExternalRecordSchema{key, "", first_layout.prepare()};
    };
    rejects([&] {
        prepare_external_record_schema(first_key, cls, empty_description, std::nullopt, first);
    });
    if (asset) {
        const auto* original_ptr = first.selectedProfile(cls);
        first.policy().m_prepareAssetRead = [&](const CContext& options) {
            options.selectCompatibility(cls, "second");
        };
        std::istringstream staged(std::string("\x0c\x07", 2));
        rejects([&] { plan_ptr->readObject(staged, 2, target, first); });
        check(staged.tellg() == std::streampos(0));
        check(first.selectedProfile(cls) == original_ptr);
        check(target.m_x == 7 && target.m_y == 12 && target.m_z == 33 && target.m_hidden == -7);
    }
}
} // namespace
int main() try {
    exercise(false);
    exercise(true);
    std::cout << "external record schema tests passed\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
