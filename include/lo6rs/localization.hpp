#pragma once
#include <lo6rs/formats.hpp>
#include <lo6rs/reflection/native_type.hpp>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <compare>
namespace lo6rs::localization {
class CLocalizedString;
namespace detail {
void collect(const CLocalizedString&);
}
// The source key is independent of both the active language and presentation.
class CLocalizedString {
    memory::String m_source;
    std::optional<memory::String> m_context;
    bool m_bLocalizable = true;

public:
    CLocalizedString() = default;
    explicit CLocalizedString(std::string_view source, std::optional<std::string_view> context = {})
        : m_source(source) {
        if (context)
            m_context.emplace(*context);
        detail::collect(*this);
    }
    /// Ordinary wire text: never collected or passed through a language pack.
    static CLocalizedString literal(std::string_view source) {
        CLocalizedString result;
        result.m_source = source;
        result.m_bLocalizable = false;
        return result;
    }
    bool localizable() const noexcept {
        return m_bLocalizable;
    }
    const memory::String& source() const noexcept {
        return m_source;
    }
    const std::optional<memory::String>& context() const noexcept {
        return m_context;
    }
    auto operator<=>(const CLocalizedString&) const = default;
};
} // namespace lo6rs::localization
namespace lo6rs::detail {
template <> struct CResultNativeStorage<localization::CLocalizedString> : std::true_type {};
} // namespace lo6rs::detail
namespace lo6rs::serialization {
template <class F> struct CCodec<localization::CLocalizedString, F> {
    static void write(std::ostream& out, const localization::CLocalizedString& value,
                      const CContext& c) {
        if (!value.localizable())
            throw CLegacyException("literal text requires an ordinary string descriptor");
        F::beginWrite(out);
        F::fieldWrite(out, "Source");
        CCodec<memory::String, F>::write(out, value.source(), c);
        F::fieldEndWrite(out);
        F::fieldWrite(out, "Context");
        CCodec<std::optional<memory::String>, F>::write(out, value.context(), c);
        F::fieldEndWrite(out);
        F::endWrite(out);
    }
    static localization::CLocalizedString read(std::istream& in, const CContext& c) {
        F::beginRead(in);
        F::fieldRead(in, "Source");
        auto source = CCodec<memory::String, F>::read(in, c);
        F::fieldEndRead(in);
        F::fieldRead(in, "Context");
        auto context = CCodec<std::optional<memory::String>, F>::read(in, c);
        F::fieldEndRead(in);
        F::endRead(in);
        return localization::CLocalizedString(source, context);
    }
};
} // namespace lo6rs::serialization
namespace lo6rs::localization {
/// The source key and translation context remain the persistent representation;
/// the active language affects presentation only.
class CLocalizedStringType final
    : public CCapabilityType<CLocalizedStringType, CNativeTypeBase<CLocalizedString>> {
public:
    bool supportsResultValueOperations() const noexcept override {
        return true;
    }
    CResult<memory::any> defaultValueImpl(CCallStackDebugContext&) const override {
        return memory::any(CLocalizedString{});
    }
    bool equals(const CType& rhs) const noexcept override {
        return object_cast<const CLocalizedStringType>(&rhs) != nullptr;
    }
    SemanticKind capSemanticKind() const noexcept {
        return SemanticKind::LOCALIZED_STRING;
    }
};
inline TypedType<CLocalizedString> localized_string_type() {
    return make_type<CLocalizedStringType>();
}
struct CTranslationEntry {
    CLocalizedString m_key;
    std::string m_translated;
};
} // namespace lo6rs::localization
namespace lo6rs::serialization {
template <class F> struct CCodec<localization::CTranslationEntry, F> {
    static void write(std::ostream& out, const localization::CTranslationEntry& entry,
                      const CContext& c) {
        F::beginWrite(out);
        F::fieldWrite(out, "Key");
        CCodec<localization::CLocalizedString, F>::write(out, entry.m_key, c);
        F::fieldEndWrite(out);
        F::fieldWrite(out, "Translation");
        CCodec<std::string, F>::write(out, entry.m_translated, c);
        F::fieldEndWrite(out);
        F::endWrite(out);
    }
    static localization::CTranslationEntry read(std::istream& in, const CContext& c) {
        F::beginRead(in);
        F::fieldRead(in, "Key");
        auto key = CCodec<localization::CLocalizedString, F>::read(in, c);
        F::fieldEndRead(in);
        F::fieldRead(in, "Translation");
        auto value = CCodec<std::string, F>::read(in, c);
        F::fieldEndRead(in);
        F::endRead(in);
        return {std::move(key), std::move(value)};
    }
};
} // namespace lo6rs::serialization
namespace lo6rs::localization {
// Scoped provenance is thread-local so nested file loads restore their caller's origin.
namespace detail {
inline thread_local std::optional<std::string> g_origin;
inline thread_local bool g_bSuppressCollection = false;
} // namespace detail
class CResourceOrigin {
    std::optional<std::string> m_previous;

public:
    explicit CResourceOrigin(std::string name) {
        if (name.empty())
            throw std::invalid_argument("empty resource origin");
        m_previous = std::move(detail::g_origin);
        detail::g_origin = std::move(name);
    }
    ~CResourceOrigin() {
        detail::g_origin = std::move(m_previous);
    }
    CResourceOrigin(const CResourceOrigin&) = delete;
    CResourceOrigin& operator=(const CResourceOrigin&) = delete;
};
class CExtractionCatalog {
    memory::Set<CLocalizedString> m_executable;
    memory::Map<std::string, memory::Set<CLocalizedString>, std::less<>> m_resources;

public:
    void record(const CLocalizedString& text, const std::optional<std::string>& origin = {}) {
        if (!text.localizable())
            return;
        if (origin)
            m_resources[*origin].insert(text);
        else
            m_executable.insert(text);
    }
    const auto& executable() const noexcept {
        return m_executable;
    }
    const memory::Set<CLocalizedString>& resource(std::string_view name) const {
        auto i = m_resources.find(name);
        if (i == m_resources.end())
            throw std::out_of_range("unknown localization origin");
        return i->second;
    }
    // Use numbered files and an explicit manifest, avoiding unsafe or overly
    // long filenames supplied by resource paths. Keys and origins are sorted.
    std::map<std::string, std::string> sourceFiles(const serialization::CContext& c = {}) const {
        using namespace serialization;
        std::map<std::string, std::string> out;
        auto encode = [&](const auto& keys) {
            std::ostringstream s;
            std::vector<CLocalizedString> v(keys.begin(), keys.end());
            CCodec<std::vector<CLocalizedString>, CText>::write(s, v, c);
            return s.str();
        };
        out.emplace("executable.l10n", encode(m_executable));
        std::ostringstream manifest;
        CText::beginWrite(manifest);
        std::size_t i = 0;
        for (auto& [origin, keys] : m_resources) {
            auto filename = "resource-" + std::to_string(i++) + ".l10n";
            out.emplace(filename, encode(keys));
            CText::fieldWrite(manifest, filename);
            CCodec<std::string, CText>::write(manifest, origin, c);
            CText::fieldEndWrite(manifest);
        }
        CText::endWrite(manifest);
        out.emplace("manifest.l10n", manifest.str());
        return out;
    }
    void writeFiles(const std::filesystem::path& directory,
                    const serialization::CContext& c = {}) const {
        auto files = sourceFiles(c);
        std::filesystem::create_directories(directory);
        for (auto& [name, contents] : files) {
            std::ofstream file(directory / name, std::ios::binary | std::ios::trunc);
            file.write(contents.data(), static_cast<std::streamsize>(contents.size()));
            file.close();
            if (!file)
                throw serialization::CLegacyException("cannot write localization source: " + name);
        }
    }
};
inline CExtractionCatalog& extraction_catalog() {
    static CExtractionCatalog value;
    return value;
}
namespace detail {
inline void collect(const CLocalizedString& key) {
#ifdef LO6RS_COLLECT_LOCALIZATION
    if (!g_bSuppressCollection)
        extraction_catalog().record(key, g_origin);
#else
    (void)key;
#endif
}
struct CSuppressExtraction {
    bool m_bBefore = g_bSuppressCollection;
    CSuppressExtraction() {
        g_bSuppressCollection = true;
    }
    ~CSuppressExtraction() {
        g_bSuppressCollection = m_bBefore;
    }
};
} // namespace detail
class CLanguagePack {
    memory::Map<CLocalizedString, memory::String> m_translations;

public:
    void add(CLocalizedString key, std::string translated) {
        if (!key.localizable())
            throw std::invalid_argument("literal text cannot be a translation key");
        if (!m_translations.emplace(std::move(key), memory::String(translated)).second)
            throw std::invalid_argument("duplicate translation key");
    }
    std::string translate(const CLocalizedString& key) const {
        if (!key.localizable())
            return std::string(key.source());
        auto i = m_translations.find(key);
        return std::string(i == m_translations.end() ? key.source() : i->second);
    }
    std::size_t size() const noexcept {
        return m_translations.size();
    }
    void write(std::ostream& out, const serialization::CFormat& f,
               const serialization::CContext& c = {}) const {
        using namespace serialization;
        std::vector<CTranslationEntry> entries;
        entries.reserve(size());
        for (auto& [key, value] : m_translations)
            entries.push_back({key, std::string(value)});
        write_dispatch(static_cast<ConfiguredFormats*>(nullptr), f, out, entries, c);
    }
    void read(std::istream& in, const serialization::CFormat& f,
              const serialization::CContext& c = {}) {
        using namespace serialization;
        detail::CSuppressExtraction suppress;
        auto entries = read_dispatch<std::vector<CTranslationEntry>>(
            static_cast<ConfiguredFormats*>(nullptr), f, in, c);
        CLanguagePack next;
        for (auto& entry : entries)
            next.add(std::move(entry.m_key), std::move(entry.m_translated));
        m_translations.swap(next.m_translations);
    }
};
// Non-owning startup-selected pack; caller keeps it alive until deselection.
inline const CLanguagePack*& active_language() {
    static const CLanguagePack* value_ptr = nullptr;
    return value_ptr;
}
inline void select_language(const CLanguagePack* pack_ptr) noexcept {
    active_language() = pack_ptr;
}
inline std::string translate(const CLocalizedString& key) {
    auto pack_ptr = active_language();
    return pack_ptr ? pack_ptr->translate(key) : std::string(key.source());
}
} // namespace lo6rs::localization
