#pragma once
#include <lo6rs/formats.hpp>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <compare>
namespace lo6rs::localization {
class LocalizedString;
namespace detail {
void collect(const LocalizedString&);
}
// The source key is independent of both the active language and presentation.
class LocalizedString {
    memory::String source_;
    std::optional<memory::String> context_;

public:
    LocalizedString() = default;
    explicit LocalizedString(std::string_view source, std::optional<std::string_view> context = {})
        : source_(source) {
        if (context)
            context_.emplace(*context);
        detail::collect(*this);
    }
    const memory::String& source() const noexcept {
        return source_;
    }
    const std::optional<memory::String>& context() const noexcept {
        return context_;
    }
    auto operator<=>(const LocalizedString&) const = default;
};
} // namespace lo6rs::localization
namespace lo6rs::serialization {
template <class F> struct Codec<localization::LocalizedString, F> {
    static void write(std::ostream& out, const localization::LocalizedString& value,
                      const Context& c) {
        F::begin_write(out);
        F::field_write(out, "Source");
        Codec<memory::String, F>::write(out, value.source(), c);
        F::field_end_write(out);
        F::field_write(out, "Context");
        Codec<std::optional<memory::String>, F>::write(out, value.context(), c);
        F::field_end_write(out);
        F::end_write(out);
    }
    static localization::LocalizedString read(std::istream& in, const Context& c) {
        F::begin_read(in);
        F::field_read(in, "Source");
        auto source = Codec<memory::String, F>::read(in, c);
        F::field_end_read(in);
        F::field_read(in, "Context");
        auto context = Codec<std::optional<memory::String>, F>::read(in, c);
        F::field_end_read(in);
        F::end_read(in);
        return localization::LocalizedString(source, context);
    }
};
} // namespace lo6rs::serialization
namespace lo6rs::localization {
struct TranslationEntry {
    LocalizedString key;
    std::string translated;
};
} // namespace lo6rs::localization
namespace lo6rs::serialization {
template <class F> struct Codec<localization::TranslationEntry, F> {
    static void write(std::ostream& out, const localization::TranslationEntry& entry,
                      const Context& c) {
        F::begin_write(out);
        F::field_write(out, "Key");
        Codec<localization::LocalizedString, F>::write(out, entry.key, c);
        F::field_end_write(out);
        F::field_write(out, "Translation");
        Codec<std::string, F>::write(out, entry.translated, c);
        F::field_end_write(out);
        F::end_write(out);
    }
    static localization::TranslationEntry read(std::istream& in, const Context& c) {
        F::begin_read(in);
        F::field_read(in, "Key");
        auto key = Codec<localization::LocalizedString, F>::read(in, c);
        F::field_end_read(in);
        F::field_read(in, "Translation");
        auto value = Codec<std::string, F>::read(in, c);
        F::field_end_read(in);
        F::end_read(in);
        return {std::move(key), std::move(value)};
    }
};
} // namespace lo6rs::serialization
namespace lo6rs::localization {
// Scoped provenance is thread-local so nested file loads restore their caller's origin.
namespace detail {
inline thread_local std::optional<std::string> origin;
inline thread_local bool suppress_collection = false;
} // namespace detail
class ResourceOrigin {
    std::optional<std::string> previous_;

public:
    explicit ResourceOrigin(std::string name) {
        if (name.empty())
            throw std::invalid_argument("empty resource origin");
        previous_ = std::move(detail::origin);
        detail::origin = std::move(name);
    }
    ~ResourceOrigin() {
        detail::origin = std::move(previous_);
    }
    ResourceOrigin(const ResourceOrigin&) = delete;
    ResourceOrigin& operator=(const ResourceOrigin&) = delete;
};
class ExtractionCatalog {
    memory::Set<LocalizedString> executable_;
    memory::Map<std::string, memory::Set<LocalizedString>, std::less<>> resources_;

public:
    void record(const LocalizedString& text, const std::optional<std::string>& origin = {}) {
        if (origin)
            resources_[*origin].insert(text);
        else
            executable_.insert(text);
    }
    const auto& executable() const noexcept {
        return executable_;
    }
    const memory::Set<LocalizedString>& resource(std::string_view name) const {
        auto i = resources_.find(name);
        if (i == resources_.end())
            throw std::out_of_range("unknown localization origin");
        return i->second;
    }
    // Use numbered files and an explicit manifest, avoiding unsafe or overly
    // long filenames supplied by resource paths. Keys and origins are sorted.
    std::map<std::string, std::string> source_files(const serialization::Context& c = {}) const {
        using namespace serialization;
        std::map<std::string, std::string> out;
        auto encode = [&](const auto& keys) {
            std::ostringstream s;
            std::vector<LocalizedString> v(keys.begin(), keys.end());
            Codec<std::vector<LocalizedString>, Text>::write(s, v, c);
            return s.str();
        };
        out.emplace("executable.l10n", encode(executable_));
        std::ostringstream manifest;
        Text::begin_write(manifest);
        std::size_t i = 0;
        for (auto& [origin, keys] : resources_) {
            auto filename = "resource-" + std::to_string(i++) + ".l10n";
            out.emplace(filename, encode(keys));
            Text::field_write(manifest, filename);
            Codec<std::string, Text>::write(manifest, origin, c);
            Text::field_end_write(manifest);
        }
        Text::end_write(manifest);
        out.emplace("manifest.l10n", manifest.str());
        return out;
    }
    void write_files(const std::filesystem::path& directory,
                     const serialization::Context& c = {}) const {
        auto files = source_files(c);
        std::filesystem::create_directories(directory);
        for (auto& [name, contents] : files) {
            std::ofstream file(directory / name, std::ios::binary | std::ios::trunc);
            file.write(contents.data(), static_cast<std::streamsize>(contents.size()));
            file.close();
            if (!file)
                throw serialization::Error("cannot write localization source: " + name);
        }
    }
};
inline ExtractionCatalog& extraction_catalog() {
    static ExtractionCatalog value;
    return value;
}
namespace detail {
inline void collect(const LocalizedString& key) {
#ifdef LO6RS_COLLECT_LOCALIZATION
    if (!suppress_collection)
        extraction_catalog().record(key, origin);
#else
    (void)key;
#endif
}
struct SuppressExtraction {
    bool before = suppress_collection;
    SuppressExtraction() {
        suppress_collection = true;
    }
    ~SuppressExtraction() {
        suppress_collection = before;
    }
};
} // namespace detail
class LanguagePack {
    memory::Map<LocalizedString, memory::String> translations_;

public:
    void add(LocalizedString key, std::string translated) {
        if (!translations_.emplace(std::move(key), memory::String(translated)).second)
            throw std::invalid_argument("duplicate translation key");
    }
    std::string translate(const LocalizedString& key) const {
        auto i = translations_.find(key);
        return std::string(i == translations_.end() ? key.source() : i->second);
    }
    std::size_t size() const noexcept {
        return translations_.size();
    }
    void write(std::ostream& out, const serialization::Format& f,
               const serialization::Context& c = {}) const {
        using namespace serialization;
        std::vector<TranslationEntry> entries;
        entries.reserve(size());
        for (auto& [key, value] : translations_)
            entries.push_back({key, std::string(value)});
        write_dispatch(static_cast<ConfiguredFormats*>(nullptr), f, out, entries, c);
    }
    void read(std::istream& in, const serialization::Format& f,
              const serialization::Context& c = {}) {
        using namespace serialization;
        detail::SuppressExtraction suppress;
        auto entries = read_dispatch<std::vector<TranslationEntry>>(
            static_cast<ConfiguredFormats*>(nullptr), f, in, c);
        LanguagePack next;
        for (auto& entry : entries)
            next.add(std::move(entry.key), std::move(entry.translated));
        translations_.swap(next.translations_);
    }
};
// Non-owning startup-selected pack; caller keeps it alive until deselection.
inline const LanguagePack*& active_language() {
    static const LanguagePack* value = nullptr;
    return value;
}
inline void select_language(const LanguagePack* pack) noexcept {
    active_language() = pack;
}
inline std::string translate(const LocalizedString& key) {
    auto pack = active_language();
    return pack ? pack->translate(key) : std::string(key.source());
}
} // namespace lo6rs::localization
