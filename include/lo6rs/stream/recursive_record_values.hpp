/** @file
 * @brief Prepared typed recursive references between structural record values.
 */
#pragma once
#include <lo6rs/stream/record_values.hpp>
#include <ilcpl/type_identity.hpp>

namespace lo6rs::serialization {
/** Declare each typed grammar once, then define its value codec using the
 * declared references (including self and mutual references). Preparing any
 * root requires every declaration to be defined and freezes the entire set.
 * The prepared root retains the set; recursive references are non-owning so
 * destroying all roots and the builder releases the definitions.
 *
 * References execute synchronously on the same bounded transport and context,
 * consuming one depth level per invocation in addition to any depth charged
 * by the target codec. Even a recursive definition that consumes no bytes is
 * bounded. The API does not infer a physical schema fingerprint, introduce
 * graph identity, or change the target codec's staging/publication contract.
 * Builder operations are single-threaded; consumer callbacks must not retain
 * an owning root of their own definition set or circumvent the depth budget.
 */
class CRecursiveRecordValues {
    struct CEntry {
        std::string m_name;
        ilcpl::CTypeId m_type;
        std::shared_ptr<const void> m_pCodec;
    };
    struct CDefinitions {
        memory::Vector<CEntry> m_entries;
        bool m_bPrepared = false;
    };
    std::shared_ptr<CDefinitions> m_pDefinitions = memory::make_shared<CDefinitions>();

    void requireMutable() const {
        if (m_pDefinitions->m_bPrepared)
            throw CLegacyException("recursive record definitions are already prepared");
    }
    template <class T> std::size_t index(std::string_view name) const {
        const auto& entries = m_pDefinitions->m_entries;
        for (std::size_t i = 0; i < entries.size(); ++i) {
            if (entries[i].m_name == name) {
                if (entries[i].m_type != ilcpl::type_id<CStreamRecordValue<T>>())
                    throw CLegacyException("recursive record declaration type mismatch");
                return i;
            }
        }
        throw CLegacyException("unknown recursive record declaration");
    }
    template <class T>
    static const CStreamRecordValue<T>& codec(const CDefinitions& definitions, std::size_t i) {
        if (!definitions.m_bPrepared)
            throw CLegacyException("recursive record definitions are not prepared");
        // Only the typed declaration creates references to this index, and
        // define/prepare check the exact codec type before accepting a name.
        const auto& entry = definitions.m_entries.at(i);
        if (entry.m_type != ilcpl::type_id<CStreamRecordValue<T>>() || !entry.m_pCodec)
            throw CLegacyException("invalid prepared recursive record definition");
        return *static_cast<const CStreamRecordValue<T>*>(entry.m_pCodec.get());
    }
    template <class T> CStreamRecordValue<T> reference(std::size_t i) const {
        const std::weak_ptr<const CDefinitions> weak_ptr = m_pDefinitions;
        return {[weak_ptr, i](auto& in, T& value, const CContext& c) {
                    auto definitions_ptr = weak_ptr.lock();
                    if (!definitions_ptr)
                        throw CLegacyException("recursive record definitions have expired");
                    codec<T>(*definitions_ptr, i).read(in, value, c.nested());
                },
                [weak_ptr, i](auto& out, const T& value, const CContext& c) {
                    auto definitions_ptr = weak_ptr.lock();
                    if (!definitions_ptr)
                        throw CLegacyException("recursive record definitions have expired");
                    codec<T>(*definitions_ptr, i).write(out, value, c.nested());
                }};
    }

public:
    CRecursiveRecordValues() = default;
    CRecursiveRecordValues(const CRecursiveRecordValues&) = delete;
    CRecursiveRecordValues& operator=(const CRecursiveRecordValues&) = delete;
    /// Reserve a unique nonempty name and return a non-owning typed value reference.
    template <class T> CStreamRecordValue<T> declare(std::string name) {
        requireMutable();
        auto& entries = m_pDefinitions->m_entries;
        if (name.empty() || std::any_of(entries.begin(), entries.end(),
                                        [&](const auto& entry) { return entry.m_name == name; }))
            throw CLegacyException("empty or duplicate recursive record declaration");
        auto result = reference<T>(entries.size());
        entries.push_back({std::move(name), ilcpl::type_id<CStreamRecordValue<T>>(), {}});
        return result;
    }
    /// Supply a declaration's codec exactly once. The codec may contain references
    /// to any declaration in this set, but must not execute them before preparation.
    template <class T> void define(std::string_view name, CStreamRecordValue<T> value) {
        requireMutable();
        auto& entry = m_pDefinitions->m_entries.at(index<T>(name));
        if (entry.m_pCodec)
            throw CLegacyException("duplicate recursive record definition");
        entry.m_pCodec = memory::make_shared<CStreamRecordValue<T>>(std::move(value));
    }
    /// Freeze the complete set and return an owning typed entry point. Additional
    /// entry points may be prepared for the same immutable set. No wire bytes
    /// or class names are added by the reference mechanism itself.
    template <class T> CStreamRecordValue<T> prepare(std::string_view name) {
        const auto i = index<T>(name);
        for (const auto& entry : m_pDefinitions->m_entries)
            if (!entry.m_pCodec)
                throw CLegacyException("missing recursive record definition");
        const std::shared_ptr<const CDefinitions> definitions_ptr = m_pDefinitions;
        CStreamRecordValue<T> result{
            [definitions_ptr, i](auto& in, T& value, const CContext& c) {
                codec<T>(*definitions_ptr, i).read(in, value, c.nested());
            },
            [definitions_ptr, i](auto& out, const T& value, const CContext& c) {
                codec<T>(*definitions_ptr, i).write(out, value, c.nested());
            }};
        m_pDefinitions->m_bPrepared = true;
        return result;
    }
};
} // namespace lo6rs::serialization
