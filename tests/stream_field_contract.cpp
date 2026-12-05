#include <lo6rs/configured_binary.hpp>
#include <iostream>

using namespace lo6rs;
using namespace lo6rs::serialization;

namespace {
void check(bool condition, const char* message) {
    if (!condition)
        throw std::runtime_error(message);
}
template <class Action> void rejects(Action action, const char* message) {
    try {
        action();
    } catch (const CError&) {
        return;
    }
    throw std::runtime_error(message);
}

enum class Invocation { ONCE, OMITTED, REPEATED, SUPPRESS_REPETITION, SUPPRESS_FAILURE };
// Deliberately broken consumer component. A private payload stream means its
// failure need not be reflected in the surrounding document's stream state.
class CTestFrame final : public CStreamFieldCodec {
    Invocation invocation_;
    template <class Stream, class Callback>
    void invoke(Stream& stream, const Callback& next) const {
        switch (invocation_) {
        case Invocation::ONCE:
            next(stream);
            break;
        case Invocation::OMITTED:
            break;
        case Invocation::REPEATED:
            next(stream);
            next(stream);
            break;
        case Invocation::SUPPRESS_REPETITION:
            next(stream);
            [[fallthrough]];
        case Invocation::SUPPRESS_FAILURE:
            try {
                next(stream);
            } catch (const CError&) {
            }
            break;
        }
    }

public:
    explicit CTestFrame(Invocation invocation) : invocation_(invocation) {}
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    StreamFieldSkipping skipping() const noexcept override {
        return StreamFieldSkipping::SUPPORTED;
    }
    void write(std::ostream& out, const CContext& c,
               const std::function<void(std::ostream&)>& next) const override {
        length_framed_field(varuint_index())->write(out, c, [&](auto& payload) {
            invoke(payload, next);
        });
    }
    void read(std::istream& in, const CContext& c,
              const std::function<void(std::istream&)>& next) const override {
        length_framed_field(varuint_index())->read(in, c, [&](auto& payload) {
            invoke(payload, next);
        });
    }
    void skip(std::istream& in, const CContext& c) const override {
        length_framed_field(varuint_index())->skip(in, c);
    }
};

struct CFieldRecord : CObject {
    int value = 7;
    LO6RS_DECLARE_CLASS(CFieldRecord, CObject);
};
CSerializedField failing_field() {
    auto f = CSerializedField::adapt<CFieldRecord, int>(
        "Value", integer_type<int>(), [](const CFieldRecord& r) { return r.value; },
        [](CFieldRecord& r, int value) { r.value = value; });
    f.m_customWrite = [](std::ostream&, const CObject&, const CFormat&, const CContext&) {
        throw CError("deliberate property writer failure");
    };
    f.m_customStage = [](std::istream&, CObject&, const CFormat&,
                        const CContext&) -> std::function<void()> {
        throw CError("deliberate property reader failure");
    };
    return f;
}
} // namespace
LO6RS_BEGIN_CLASS_NAMED(CFieldRecord, "FieldRecord", "FieldRecord")
LO6RS_PROPERTY(value, "Value", integer_type<int>());
LO6RS_PROFILE("failing", "Failing", {failing_field()});
LO6RS_END_CLASS()

static CCompiledBinaryFormat profile(Invocation invocation) {
    auto config = CBinaryConfiguration::packed();
    config.m_pFieldComponent = std::make_shared<CTestFrame>(invocation);
    return CCompiledBinaryFormat(std::move(config));
}

int main() {
    try {
        const CStreamIntegerShape shape{4, StreamSignedness::UNSIGNED_VALUE};
        const auto valid_frame = std::make_shared<CTestFrame>(Invocation::ONCE);
        auto valid = framed_integer(little_endian_integer(), valid_frame);
        std::stringstream bytes;
        valid->write(bytes, 42, shape);
        check(valid->read(bytes, shape) == 42, "valid framed integer did not roundtrip");
        CFieldRecord source, destination;
        destination.value = -1;
        auto good = profile(Invocation::ONCE);
        const auto document = good.encodeObject(source);
        std::istringstream input(document);
        good.readObjectStrict(input, document.size(), destination);
        check(destination.value == source.value, "valid Binary frame did not roundtrip");
        for (auto invocation :
             {Invocation::OMITTED, Invocation::REPEATED, Invocation::SUPPRESS_REPETITION}) {
            auto frame = std::make_shared<CTestFrame>(invocation);
            auto integer = framed_integer(little_endian_integer(), frame);
            rejects([&] { integer->write(bytes, 42, shape); }, "invalid integer write accepted");
            std::istringstream payload(bytes.str());
            rejects([&] { integer->read(payload, shape); }, "invalid integer read accepted");
            auto bad = profile(invocation);
            rejects([&] { bad.encodeObject(source); }, "invalid Binary write accepted");
            destination.value = -1;
            std::istringstream malformed(document);
            rejects([&] { bad.readObjectStrict(malformed, document.size(), destination); },
                    "invalid Binary read accepted");
            check(destination.value == -1, "failed Binary read published a value");
        }
        auto bad = profile(Invocation::SUPPRESS_FAILURE);
        CContext failing;
        failing.select(CFieldRecord::staticClassInfo(), "failing");
        rejects([&] { bad.encodeObject(source, failing); }, "suppressed Binary write accepted");
        std::istringstream empty(std::string(1, '\0'));
        rejects([&] { bad.readObjectStrict(empty, 1, destination, failing); },
                "suppressed Binary read accepted");
        check(destination.value == -1, "suppressed failure published a value");
        auto frame = std::make_shared<CTestFrame>(Invocation::SUPPRESS_FAILURE);
        auto integer = framed_integer(little_endian_integer(), frame);
        rejects([&] { integer->write(bytes, UINT64_MAX, shape); },
                "suppressed integer write accepted");
        std::istringstream truncated(std::string(1, '\0'));
        rejects([&] { integer->read(truncated, shape); }, "suppressed integer read accepted");
        std::cout << "stream field continuation contract passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
