#pragma once
namespace lo6rs::serialization {
// Consumer test format: tagged records and sequences, length-framed leaf
// payloads. The payload itself need not identify its type. Not a core format.
struct CFramed : CBinary {
    static constexpr std::string_view ID = "framed", LABEL = "Test framed binary";
    static constexpr bool GENERIC_REFERENCE_SCAN = true;
    static constexpr unsigned char OBJECT = 0xf1, FIELD = 0xf2, END = 0xf3, SEQUENCE = 0xf4,
                                   LEAF = 0xf5;
    static void tag(std::ostream& out, unsigned char value) {
        out.put(static_cast<char>(value));
        if (!out)
            throw CLegacyException("framed write failed");
    }
    static void expect(std::istream& in, unsigned char value) {
        if (in.get() != value)
            throw CLegacyException("unexpected framed tag");
    }
    static void beginWrite(std::ostream& out) {
        tag(out, OBJECT);
    }
    static void endWrite(std::ostream& out) {
        tag(out, END);
    }
    static void fieldWrite(std::ostream& out, std::string_view name) {
        tag(out, FIELD);
        CBinary::stringWrite(out, name);
    }
    static void beginRead(std::istream& in) {
        expect(in, OBJECT);
    }
    static void endRead(std::istream& in) {
        expect(in, END);
    }
    static std::optional<std::string> nextField(std::istream& in, const CContext& c) {
        if (in.peek() == END)
            return std::nullopt;
        expect(in, FIELD);
        auto key = CBinary::stringRead(in, c.limits().m_maxString);
        if (key.empty())
            throw CLegacyException("empty framed key");
        return key;
    }
    static void fieldRead(std::istream& in, std::string_view name) {
        auto key = nextField(in, CContext{});
        if (!key || *key != name)
            throw CLegacyException("unexpected framed field");
    }
    static void sequenceBeginWrite(std::ostream& out, std::size_t n) {
        tag(out, SEQUENCE);
        CBinary::sequenceBeginWrite(out, n);
    }
    static std::size_t sequenceBeginRead(std::istream& in) {
        expect(in, SEQUENCE);
        return CBinary::sequenceBeginRead(in);
    }
    template <class T> static void scalarWrite(std::ostream& out, T value) {
        tag(out, LEAF);
        CBinary::sequenceBeginWrite(out, sizeof(T));
        CBinary::scalarWrite(out, value);
    }
    template <class T> static T scalarRead(std::istream& in) {
        expect(in, LEAF);
        if (CBinary::sequenceBeginRead(in) != sizeof(T))
            throw CLegacyException("incorrect framed scalar size");
        return CBinary::scalarRead<T>(in);
    }
    static void stringWrite(std::ostream& out, std::string_view value) {
        tag(out, LEAF);
        CBinary::stringWrite(out, value);
    }
    static std::string stringRead(std::istream& in, std::size_t max) {
        expect(in, LEAF);
        return CBinary::stringRead(in, max);
    }
    static CGenericValue readGeneric(std::istream& in, const CContext& c) {
        CGenericValue result;
        result.m_kind = CGenericValue::Kind::FRAGMENT;
        auto take = [&]() -> unsigned char {
            if (result.m_spelling.size() >= c.limits().m_maxString)
                throw CLegacyException("framed opaque byte limit");
            auto ch = in.get();
            if (ch == EOF)
                throw CLegacyException("truncated framed value");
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
            if (n > c.limits().m_maxString - result.m_spelling.size())
                throw CLegacyException("framed opaque byte limit");
            while (n--)
                take();
        };
        auto capture = [&](auto&& self, std::size_t depth) -> void {
            if (depth >= c.limits().m_maxDepth)
                throw CLegacyException("framed opaque depth limit");
            switch (take()) {
            case LEAF:
                payload(length());
                break;
            case SEQUENCE: {
                auto n = length();
                if (n > c.limits().m_maxCollection)
                    throw CLegacyException("framed sequence limit");
                while (n--)
                    self(self, depth + 1);
                break;
            }
            case OBJECT: {
                std::size_t n = 0;
                while (in.peek() != END) {
                    if (n++ >= c.limits().m_maxCollection || take() != FIELD)
                        throw CLegacyException("invalid framed object");
                    auto size = length();
                    if (!size)
                        throw CLegacyException("empty framed key");
                    payload(size);
                    self(self, depth + 1);
                }
                take();
                break;
            }
            default:
                throw CLegacyException("unknown framed tag");
            }
        };
        capture(capture, 0);
        return result;
    }
    static bool completeGenericValue(std::istream& in) {
        return !in.fail() && in.rdbuf()->sgetc() == EOF;
    }
    // This fixture's scalar/collection payloads are fixed-width or length
    // framed and byte round-tripping is its explicit losslessness contract.
    static bool candidateValueEquivalent(const CRuntimeValue&, std::string_view source,
                                         std::string_view witness, const CContext&) {
        return source == witness;
    }
    static void writeGeneric(std::ostream& out, const CGenericValue& value, const CContext& c) {
        auto bytes = value.render();
        std::istringstream check(bytes);
        (void)readGeneric(check, c);
        if (check.peek() != EOF)
            throw CLegacyException("trailing framed opaque bytes");
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        if (!out)
            throw CLegacyException("framed opaque write failed");
    }
};
// The same framing can preserve opaque values without promising candidate
// decoding or structural reference discovery.
struct CFramedOpaqueOnly : CFramed {
    static constexpr std::string_view ID = "framed-opaque", LABEL = "Opaque-only framed binary";
    static constexpr bool GENERIC_REFERENCE_SCAN = false;
    static bool completeGenericValue(std::istream&) = delete;
};
// A complete decoder is not by itself evidence of lossless inference.
struct CFramedCompleteOnly : CFramed {
    static constexpr std::string_view ID = "framed-complete", LABEL = "Complete-only framed binary";
    static bool candidateValueEquivalent(const CRuntimeValue&, std::string_view, std::string_view,
                                         const CContext&) = delete;
};
// Consumer-defined physical table and identity domain, using the same
// framed field grammar for ordinary core reconstruction and recovery.
struct CStagedFramed : CFramed {
    static constexpr std::string_view ID = "staged-framed", LABEL = "Staged framed recovery";
    static std::string graphAllocateIdentity(const CObject&, std::size_t, const CContext&);
    static void graphReferenceWrite(std::ostream&, std::string_view, const CContext&);
    static std::string graphReferenceRead(std::istream&, const CContext&);
    static void graphEnvelopeWrite(std::ostream&, std::span<const CInlineGraphRecord>,
                                   const CContext&);
    static memory::Vector<CInlineGraphRecord> graphEnvelopeRead(std::istream&, const CContext&);
    static std::string opaqueContextKey(const CContext&);
    static bool candidateValueEquivalent(const CRuntimeValue&, std::string_view, std::string_view,
                                         const CContext&);
};
using ConfiguredFormats = std::tuple<CText, CBinary, CWire, CFramed, CFramedOpaqueOnly,
                                     CFramedCompleteOnly, CStagedFramed>;
} // namespace lo6rs::serialization
