#include "cases.hpp"
#include <lo6rs/lo6rs.hpp>
#include <limits>
using namespace lo6rs;
using namespace lo6rs::serialization;
using namespace lo6rs::localization;
struct CModel : CObject {
    std::int64_t m_wide = 1;
    unsigned int m_unsignedValue = 2;
    float m_fraction = 0.5f;
    bool m_bEnabled = true;
    std::vector<std::optional<int>> m_values{1, std::nullopt};
    int take(int n) {
        m_wide -= n;
        return n;
    }
    LO6RS_DECLARE_CLASS(CModel, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CModel, "Model", "Presentation Model")
LO6RS_PROPERTY_NAMED(m_wide, "wide", "Wide", integer_type<std::int64_t>());
LO6RS_PROPERTY_NAMED(m_unsignedValue, "unsigned_value", "Unsigned", integer_type<unsigned int>());
LO6RS_PROPERTY_NAMED(m_fraction, "fraction", "Fraction", float_type<float>());
LO6RS_PROPERTY_NAMED(m_bEnabled, "enabled", "Enabled", boolean_type());
LO6RS_PROPERTY_NAMED(m_values, "values", "Values",
               sequence_type<std::optional<int>>(optional_type<int>(integer_type<int>(0, 10))));
LO6RS_METHOD(take, "Take", integer_type<int>(), integer_type<int>(0, 10));
LO6RS_END_CLASS()
FORMAT_CASE(language_pack_duplicate_file_does_not_replace_active_entries) {
    CLanguagePack pack;
    CLocalizedString old("old");
    pack.add(old, "retained");
    CLocalizedString key("new", "context");
    std::stringstream in;
    CCodec<std::vector<CTranslationEntry>, F>::write(in, {{key, "a"}, {key, "b"}}, {});
    REJECTS(pack.read(in, format<F>()));
    CHECK(pack.size() == 1 && pack.translate(old) == "retained" && pack.translate(key) == "new");
}
FORMAT_CASE(language_pack_read_replaces_instead_of_merging) {
    CLanguagePack pack, new_pack;
    CLocalizedString old("old"), key("new");
    pack.add(old, "previous");
    new_pack.add(key, "translated");
    std::stringstream in;
    new_pack.write(in, format<F>());
    pack.read(in, format<F>());
    CHECK(pack.size() == 1 && pack.translate(old) == "old" && pack.translate(key) == "translated");
}
FORMAT_CASE(localized_keys_distinguish_absent_and_empty_context) {
    CLocalizedString a("open"), b("open", "");
    std::stringstream s;
    CCodec<CLocalizedString, F>::write(s, a, {});
    if constexpr (std::same_as<F, CText>)
        s << ' ';
    CCodec<CLocalizedString, F>::write(s, b, {});
    auto x = CCodec<CLocalizedString, F>::read(s, {});
    auto y = CCodec<CLocalizedString, F>::read(s, {});
    CHECK(x == a && y == b && x != y);
}
CASE(empty_translation_is_not_a_missing_translation) {
    CLanguagePack p;
    CLocalizedString a("source"), b("source", "other");
    p.add(a, "");
    CHECK(p.translate(a).empty() && p.translate(b) == "source");
}
CASE(extraction_deduplicates_per_origin_not_globally) {
    CExtractionCatalog c;
    CLocalizedString a("source", "context");
    c.record(a);
    c.record(a);
    c.record(a, "one");
    c.record(a, "one");
    c.record(a, "two");
    CHECK(c.executable().size() == 1 && c.resource("one").size() == 1 &&
          c.resource("two").size() == 1);
}
CASE(language_switch_does_not_change_key) {
    CLocalizedString a("source", "context");
    CLanguagePack p, q;
    p.add(a, "one");
    q.add(a, "two");
    select_language(&p);
    CHECK(translate(a) == "one");
    select_language(&q);
    CHECK(translate(a) == "two");
    select_language(nullptr);
    CHECK(translate(a) == "source" && a.context() == "context");
}
CASE(script_rejects_nan_without_native_mutation) {
    CModel m;
    scripting::CSession s;
    auto t = s.bind(m);
    REJECTS(s.set(t, "fraction", std::numeric_limits<double>::quiet_NaN()));
    CHECK(m.m_fraction == 0.5f);
}
CASE(script_rejects_infinity_without_native_mutation) {
    CModel m;
    scripting::CSession s;
    auto t = s.bind(m);
    REJECTS(s.set(t, "wide", std::numeric_limits<double>::infinity()));
    CHECK(m.m_wide == 1);
}
CASE(script_accepts_largest_safe_integer) {
    CModel m;
    scripting::CSession s;
    auto t = s.bind(m);
    s.set(t, "wide", 9007199254740991.0);
    CHECK(m.m_wide == INT64_C(9007199254740991) &&
          std::get<double>(s.get(t, "wide")) == 9007199254740991.0);
}
CASE(script_rejects_unsafe_integer_input) {
    CModel m;
    scripting::CSession s;
    auto t = s.bind(m);
    REJECTS(s.set(t, "wide", 9007199254740992.0));
    CHECK(m.m_wide == 1);
}
CASE(script_rejects_unsafe_native_integer_output) {
    CModel m;
    m.m_wide = INT64_MAX;
    scripting::CSession s;
    auto t = s.bind(m);
    REJECTS(s.get(t, "wide"));
    CHECK(m.m_wide == INT64_MAX);
}
CASE(script_rejects_negative_unsigned) {
    CModel m;
    scripting::CSession s;
    auto t = s.bind(m);
    REJECTS(s.set(t, "unsigned_value", -1.0));
    CHECK(m.m_unsignedValue == 2);
}
CASE(script_rejects_float_overflow) {
    CModel m;
    scripting::CSession s;
    auto t = s.bind(m);
    REJECTS(s.set(t, "fraction", std::numeric_limits<double>::max()));
    CHECK(m.m_fraction == 0.5f);
}
CASE(script_does_not_coerce_boolean_from_number) {
    CModel m;
    scripting::CSession s;
    auto t = s.bind(m);
    REJECTS(s.set(t, "enabled", 0.0));
    CHECK(m.m_bEnabled);
}
CASE(script_nested_invalid_element_does_not_partially_update) {
    CModel m;
    scripting::CSession s;
    auto t = s.bind(m);
    REJECTS(s.set(t, "values", scripting::Array{2.0, std::monostate{}, 11.0}));
    CHECK(m.m_values == std::vector<std::optional<int>>({1, std::nullopt}));
}
CASE(script_wrong_argument_count_has_no_native_side_effect) {
    CModel m;
    scripting::CSession s;
    auto t = s.bind(m);
    REJECTS(s.invoke(t, "take", {1.0, 2.0}));
    CHECK(m.m_wide == 1);
}
CASE(script_expired_token_never_rebinds_to_replacement) {
    scripting::CSession s;
    auto m_ptr = std::make_unique<CModel>();
    auto old = s.bind(*m_ptr);
    m_ptr.reset();
    auto n_ptr = std::make_unique<CModel>();
    auto fresh = s.bind(*n_ptr);
    CHECK(old != fresh);
    REJECTS(s.set(old, "wide", 5.0));
    CHECK(n_ptr->m_wide == 1);
}
int main(int argc, char** argv_ptr) {
    return contracts::run(argc, argv_ptr);
}
