/** @file
 * @brief Typed identities and operation-local storage for ordered record metadata.
 */
#pragma once
#include <lo6rs/formats/contracts.hpp>
#include <lo6rs/memory.hpp>
#include <lo6rs/failure_reporting.hpp>
#include <algorithm>
#include <memory>
#include <type_traits>
#include <utility>

namespace lo6rs::serialization {
template <class Record> class CStreamRecordLayout;
namespace stream_detail {
class CRecordLocals;
}

/// A typed dependency identity, not a stored value. Copies identify the same slot.
/// Independently constructed keys identify different slots, even of the same type.
/// Each record invocation owns its own values; a key never retains decoded data.
template <class T> class CStreamRecordLocal {
    static_assert(std::is_object_v<T> && std::is_same_v<T, std::remove_cv_t<T>>);
    std::shared_ptr<const unsigned char> m_identity_ptr = memory::make_shared<unsigned char>(0);
    friend class stream_detail::CRecordLocals;
    template <class Record> friend class CStreamRecordLayout;
};

namespace stream_detail {
/// Private frame shared by the fields of one record, not by nested records.
/// A typed key is the only way to insert or retrieve its corresponding value.
class CRecordLocals {
    struct CEntry {
        std::shared_ptr<const unsigned char> m_identity_ptr;
        std::shared_ptr<const void> m_value_ptr;
    };
    memory::Vector<CEntry> m_entries;

public:
    template <class T>
    CResult<std::monostate> setImpl(const CStreamRecordLocal<T>& key, T value,
                                    CCallStackDebugContext& ctx) {
        if (!key.m_identity_ptr ||
            std::any_of(m_entries.begin(), m_entries.end(), [&](const auto& entry) {
                return entry.m_identity_ptr == key.m_identity_ptr;
            }))
            LO6RS_FAIL(ctx, CError("invalid or duplicate record local"));
        m_entries.push_back({key.m_identity_ptr, memory::make_shared<T>(std::move(value))});
        return std::monostate{};
    }
    template <class T> const T* find(const CStreamRecordLocal<T>& key) const noexcept {
        for (const auto& entry : m_entries) {
            if (entry.m_identity_ptr == key.m_identity_ptr)
                return static_cast<const T*>(entry.m_value_ptr.get());
        }
        return nullptr;
    }
};
} // namespace stream_detail
} // namespace lo6rs::serialization
