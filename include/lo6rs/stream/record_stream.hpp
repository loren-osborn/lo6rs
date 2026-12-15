/** @file
 * @brief EOF-delimited independent byte-ended records, without wire framing.
 */
#pragma once
#include <lo6rs/stream/record_layout.hpp>

namespace lo6rs::serialization {
/// Read independent records until physical EOF at a record boundary. The
/// entire collection is private until success. A zero-byte record is invalid.
/// The host stream must report transport errors via stream state/exceptions;
/// a streambuf that reports an I/O error as EOF cannot be distinguished.
/// Consumer-owned shared formatState is not automatically rolled back.
template <class Record>
std::vector<Record> read_records_to_eof(std::istream& in, const CStreamRecordLayout<Record>& layout,
                                        const CSerializationOptions& options = {}) {
    CContext c(options);
    detail::CLimitedInput limit(in.rdbuf(), c.limits().m_maxGraphBytes);
    std::istream bounded(&limit);
    std::vector<Record> result;
    for (;;) {
        if (!in)
            throw CLegacyException("invalid record stream input");
        // Probe the physical source only between complete records. A budget
        // exhaustion is not EOF when another physical byte remains.
        if (in.peek() == std::char_traits<char>::eof()) {
            if (in.bad() || !in.eof())
                throw CLegacyException("record stream input failure");
            return result;
        }
        if (!limit.remaining() || result.size() >= c.limits().m_maxCollection)
            throw CLegacyException("record stream limit exceeded");
        const auto before = limit.remaining();
        auto child = c.sequenceElement();
        child.limits().m_maxGraphBytes = before;
        auto record = layout.readPrefix(bounded, child);
        if (limit.remaining() == before)
            throw CLegacyException("EOF record must consume physical bytes");
        result.push_back(std::move(record));
    }
}

/// Stage all independent records under one aggregate byte and count limit.
/// No output is published on a semantic/codec error. Use a fresh consumer
/// session per operation, and publish the returned bytes only on success.
template <class Record>
std::string encode_record_stream(const std::vector<Record>& records,
                                 const CStreamRecordLayout<Record>& layout,
                                 const CSerializationOptions& options = {}) {
    CContext c(options);
    if (records.size() > c.limits().m_maxCollection)
        throw CLegacyException("record stream collection limit exceeded");
    std::string result;
    for (const auto& record : records) {
        auto child = c.sequenceElement();
        child.limits().m_maxGraphBytes = c.limits().m_maxGraphBytes - result.size();
        auto bytes = layout.encode(record, child);
        if (bytes.empty())
            throw CLegacyException("EOF record must produce physical bytes");
        result += bytes;
    }
    return result;
}
} // namespace lo6rs::serialization
