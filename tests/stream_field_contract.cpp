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
    } catch (const Error&) {
        return;
    }
    throw std::runtime_error(message);
}

enum class Invocation { once, omitted, repeated, suppress_repetition, suppress_failure };
// Deliberately broken consumer component. A private payload stream means its
// failure need not be reflected in the surrounding document's stream state.
class TestFrame final : public StreamFieldCodec {
    Invocation invocation_;
    template <class Stream, class Callback> void invoke(Stream& stream, const Callback& next) const {
        switch (invocation_) {
        case Invocation::once:
            next(stream);
            break;
        case Invocation::omitted:
            break;
        case Invocation::repeated:
            next(stream);
            next(stream);
            break;
        case Invocation::suppress_repetition:
            next(stream);
            [[fallthrough]];
        case Invocation::suppress_failure:
            try {
                next(stream);
            } catch (const Error&) {
            }
            break;
        }
    }

public:
    explicit TestFrame(Invocation invocation) : invocation_(invocation) {}
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::binary_only;
    }
    StreamFieldSkipping skipping() const noexcept override {
        return StreamFieldSkipping::supported;
    }
    void write(std::ostream& out, const Context& c,
               const std::function<void(std::ostream&)>& next) const override {
        length_framed_field(varuint_index())->write(out, c,
                                                     [&](auto& payload) { invoke(payload, next); });
    }
    void read(std::istream& in, const Context& c,
              const std::function<void(std::istream&)>& next) const override {
        length_framed_field(varuint_index())->read(in, c,
                                                    [&](auto& payload) { invoke(payload, next); });
    }
    void skip(std::istream& in, const Context& c) const override {
        length_framed_field(varuint_index())->skip(in, c);
    }
};

struct FieldRecord : CObject {
    int value = 7;
    LO6RS_DECLARE_CLASS(FieldRecord, CObject);
};
CSerializedField failing_field() {
    auto f = CSerializedField::adapt<FieldRecord, int>(
        "Value", integer_type<int>(), [](const FieldRecord& r) { return r.value; },
        [](FieldRecord& r, int value) { r.value = value; });
    f.custom_write = [](std::ostream&, const CObject&, const Format&, const Context&) {
        throw Error("deliberate property writer failure");
    };
    f.custom_stage = [](std::istream&, CObject&, const Format&, const Context&)
        -> std::function<void()> { throw Error("deliberate property reader failure"); };
    return f;
}
} // namespace
LO6RS_BEGIN_CLASS(FieldRecord, "FieldRecord")
LO6RS_PROPERTY(value, "Value", integer_type<int>());
LO6RS_PROFILE("failing", "Failing", {failing_field()});
LO6RS_END_CLASS()

static CompiledBinaryFormat profile(Invocation invocation) {
    auto config = BinaryConfiguration::packed();
    config.field_component = std::make_shared<TestFrame>(invocation);
    return CompiledBinaryFormat(std::move(config));
}

int main() {
    try {
        const StreamIntegerShape shape{4, StreamSignedness::unsigned_value};
        const auto valid_frame = std::make_shared<TestFrame>(Invocation::once);
        auto valid = framed_integer(little_endian_integer(), valid_frame);
        std::stringstream bytes;
        valid->write(bytes, 42, shape);
        check(valid->read(bytes, shape) == 42, "valid framed integer did not roundtrip");
        FieldRecord source, destination;
        destination.value = -1;
        auto good = profile(Invocation::once);
        const auto document = good.encode_object(source);
        std::istringstream input(document);
        good.read_object_strict(input, document.size(), destination);
        check(destination.value == source.value, "valid Binary frame did not roundtrip");
        for (auto invocation : {Invocation::omitted, Invocation::repeated,
                                Invocation::suppress_repetition}) {
            auto frame = std::make_shared<TestFrame>(invocation);
            auto integer = framed_integer(little_endian_integer(), frame);
            rejects([&] { integer->write(bytes, 42, shape); }, "invalid integer write accepted");
            std::istringstream payload(bytes.str());
            rejects([&] { integer->read(payload, shape); }, "invalid integer read accepted");
            auto bad = profile(invocation);
            rejects([&] { bad.encode_object(source); }, "invalid Binary write accepted");
            destination.value = -1;
            std::istringstream malformed(document);
            rejects([&] { bad.read_object_strict(malformed, document.size(), destination); },
                    "invalid Binary read accepted");
            check(destination.value == -1, "failed Binary read published a value");
        }
        auto bad = profile(Invocation::suppress_failure);
        Context failing;
        failing.select(FieldRecord::static_class_info(), "failing");
        rejects([&] { bad.encode_object(source, failing); }, "suppressed Binary write accepted");
        std::istringstream empty(std::string(1, '\0'));
        rejects([&] { bad.read_object_strict(empty, 1, destination, failing); },
                "suppressed Binary read accepted");
        check(destination.value == -1, "suppressed failure published a value");
        auto frame = std::make_shared<TestFrame>(Invocation::suppress_failure);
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
