#pragma once
namespace lo6rs::serialization {
// Consumer test format: tagged records and sequences, length-framed leaf
// payloads. The payload itself need not identify its type. Not a core format.
struct Framed : CBinary {
    static constexpr std::string_view id = "framed", label = "Test framed binary";
    static constexpr bool generic_reference_scan = true;
    static constexpr unsigned char object = 0xf1, field = 0xf2, end = 0xf3, sequence = 0xf4,
                                   leaf = 0xf5;
    static void tag(std::ostream& out, unsigned char value) {
        out.put(static_cast<char>(value));
        if (!out)
            throw CError("framed write failed");
    }
    static void expect(std::istream& in, unsigned char value) {
        if (in.get() != value)
            throw CError("unexpected framed tag");
    }
    static void begin_write(std::ostream& out) {
        tag(out, object);
    }
    static void end_write(std::ostream& out) {
        tag(out, end);
    }
    static void field_write(std::ostream& out, std::string_view name) {
        tag(out, field);
        CBinary::stringWrite(out, name);
    }
    static void begin_read(std::istream& in) {
        expect(in, object);
    }
    static void end_read(std::istream& in) {
        expect(in, end);
    }
    static std::optional<std::string> next_field(std::istream& in, const CContext& c) {
        if (in.peek() == end)
            return std::nullopt;
        expect(in, field);
        auto key = CBinary::stringRead(in, c.m_maxString);
        if (key.empty())
            throw CError("empty framed key");
        return key;
    }
    static void field_read(std::istream& in, std::string_view name) {
        auto key = next_field(in, CContext{});
        if (!key || *key != name)
            throw CError("unexpected framed field");
    }
    static void sequence_begin_write(std::ostream& out, std::size_t n) {
        tag(out, sequence);
        CBinary::sequence_begin_write(out, n);
    }
    static std::size_t sequence_begin_read(std::istream& in) {
        expect(in, sequence);
        return CBinary::sequence_begin_read(in);
    }
    template <class T> static void scalar_write(std::ostream& out, T value) {
        tag(out, leaf);
        CBinary::sequence_begin_write(out, sizeof(T));
        CBinary::scalar_write(out, value);
    }
    template <class T> static T scalar_read(std::istream& in) {
        expect(in, leaf);
        if (CBinary::sequence_begin_read(in) != sizeof(T))
            throw CError("incorrect framed scalar size");
        return CBinary::scalar_read<T>(in);
    }
    static void stringWrite(std::ostream& out, std::string_view value) {
        tag(out, leaf);
        CBinary::stringWrite(out, value);
    }
    static std::string stringRead(std::istream& in, std::size_t max) {
        expect(in, leaf);
        return CBinary::stringRead(in, max);
    }
    static CGenericValue read_generic(std::istream& in, const CContext& c) {
        CGenericValue result;
        result.kind = CGenericValue::Kind::FRAGMENT;
        auto take = [&]() -> unsigned char {
            if (result.m_spelling.size() >= c.m_maxString)
                throw CError("framed opaque byte limit");
            auto ch = in.get();
            if (ch == EOF)
                throw CError("truncated framed value");
            result.m_spelling.push_back(static_cast<char>(ch));
            return static_cast<unsigned char>(ch);
        };
        auto length = [&] {
            std::uint32_t n = 0;
            for (unsigned i = 0; i < 4; ++i)
                n |= std::uint32_t(take()) << (8 * i);
            return n;
        };
        auto payload = [&](std::size_t n) {
            if (n > c.m_maxString - result.m_spelling.size())
                throw CError("framed opaque byte limit");
            while (n--)
                take();
        };
        auto capture = [&](auto&& self, std::size_t depth) -> void {
            if (depth >= c.m_maxDepth)
                throw CError("framed opaque depth limit");
            switch (take()) {
            case leaf:
                payload(length());
                break;
            case sequence: {
                auto n = length();
                if (n > c.m_maxCollection)
                    throw CError("framed sequence limit");
                while (n--)
                    self(self, depth + 1);
                break;
            }
            case object: {
                std::size_t n = 0;
                while (in.peek() != end) {
                    if (n++ >= c.m_maxCollection || take() != field)
                        throw CError("invalid framed object");
                    auto size = length();
                    if (!size)
                        throw CError("empty framed key");
                    payload(size);
                    self(self, depth + 1);
                }
                take();
                break;
            }
            default:
                throw CError("unknown framed tag");
            }
        };
        capture(capture, 0);
        return result;
    }
    static bool complete_generic_value(std::istream& in) {
        return !in.fail() && in.rdbuf()->sgetc() == EOF;
    }
    // This fixture's scalar/collection payloads are fixed-width or length
    // framed and byte round-tripping is its explicit losslessness contract.
    static bool candidate_value_equivalent(const CRuntimeValue&, std::string_view source,
                                           std::string_view witness, const CContext&) {
        return source == witness;
    }
    static void write_generic(std::ostream& out, const CGenericValue& value, const CContext& c) {
        auto bytes = value.render();
        std::istringstream check(bytes);
        (void)read_generic(check, c);
        if (check.peek() != EOF)
            throw CError("trailing framed opaque bytes");
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        if (!out)
            throw CError("framed opaque write failed");
    }
};
// The same framing can preserve opaque values without promising candidate
// decoding or structural reference discovery.
struct FramedOpaqueOnly : Framed {
    static constexpr std::string_view id = "framed-opaque", label = "Opaque-only framed binary";
    static constexpr bool generic_reference_scan = false;
    static bool complete_generic_value(std::istream&) = delete;
};
// A complete decoder is not by itself evidence of lossless inference.
struct FramedCompleteOnly : Framed {
    static constexpr std::string_view id = "framed-complete", label = "Complete-only framed binary";
    static bool candidate_value_equivalent(const CRuntimeValue&, std::string_view, std::string_view,
                                           const CContext&) = delete;
};
// Consumer-defined physical table and identity domain, using the same
// framed field grammar for ordinary core reconstruction and recovery.
struct StagedFramed : Framed {
    static constexpr std::string_view id = "staged-framed", label = "Staged framed recovery";
    static std::string graph_allocate_identity(const CObject&, std::size_t, const CContext&);
    static void graph_reference_write(std::ostream&, std::string_view, const CContext&);
    static std::string graph_reference_read(std::istream&, const CContext&);
    static void graph_envelope_write(std::ostream&, std::span<const CInlineGraphRecord>,
                                     const CContext&);
    static memory::Vector<CInlineGraphRecord> graph_envelope_read(std::istream&, const CContext&);
    static std::string opaque_context_key(const CContext&);
    static bool candidate_value_equivalent(const CRuntimeValue&, std::string_view, std::string_view,
                                           const CContext&);
};
using ConfiguredFormats =
    std::tuple<CText, CBinary, CWire, Framed, FramedOpaqueOnly, FramedCompleteOnly, StagedFramed>;
} // namespace lo6rs::serialization
