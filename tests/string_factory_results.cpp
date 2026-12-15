#include <lo6rs/stream/strings.hpp>
#include <cassert>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::serialization;
int main() {
    assert(tryLengthPrefixedString(nullptr).encounteredError());
    assert(tryLengthPrefixedTerminatedString(nullptr).encounteredError());
    assert(tryLengthPrefixedTerminatedString(varuint_index(), static_cast<EmbeddedNulPolicy>(-1)).encounteredError());
    assert(tryHexTextString(nullptr).encounteredError());
    const auto length = tryLengthPrefixedString(varuint_index());
    const auto terminated = tryLengthPrefixedTerminatedString(varuint_index(), EmbeddedNulPolicy::ALLOW);
    assert(length.hasValue() && terminated.hasValue());
    const auto hex = tryHexTextString(length.value());
    assert(hex.hasValue());
    const std::string text("a\0b", 3);
    CContext c;
    for (const auto& codec : {length.value(), terminated.value(), hex.value()}) {
        std::stringstream stream;
        assert(codec->tryWrite(stream, text, c).hasValue());
        const auto read = codec->tryRead(stream, c);
        assert(read.hasValue() && read.value() == text);
        const auto truncated = stream.str().substr(0, stream.str().size() - 1);
        std::istringstream malformed(truncated);
        assert(codec->tryRead(malformed, c).encounteredError());
    }
    std::stringstream invalid;
    const auto strict = tryLengthPrefixedTerminatedString(varuint_index());
    assert(strict.value()->tryWrite(invalid, text, c).encounteredError());
    assert(invalid.str().empty());
}
