#include <lo6rs/stream/strings.hpp>
#include <cstdio>
#include <cstdlib>
#include <source_location>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::serialization;

namespace {
void check(bool condition, std::source_location loc = std::source_location::current()) {
    if (!condition) {
        std::fprintf(stderr, "failed at %u\n", static_cast<unsigned>(loc.line()));
        std::abort();
    }
}
} // namespace

int main() {
    check(tryLengthPrefixedString(nullptr).encounteredError());
    check(tryLengthPrefixedTerminatedString(nullptr).encounteredError());
    check(tryLengthPrefixedTerminatedString(varuint_index(), static_cast<EmbeddedNulPolicy>(-1))
              .encounteredError());
    check(tryHexTextString(nullptr).encounteredError());
    const auto length = tryLengthPrefixedString(varuint_index());
    const auto terminated =
        tryLengthPrefixedTerminatedString(varuint_index(), EmbeddedNulPolicy::ALLOW);
    check(length.hasValue() && terminated.hasValue());
    const auto hex = tryHexTextString(length.value());
    check(hex.hasValue());
    const std::string text("a\0b", 3);
    CContext c;
    for (const auto& codec : {length.value(), terminated.value(), hex.value()}) {
        std::stringstream stream;
        check(codec->tryWrite(stream, text, c).hasValue());
        const auto read = codec->tryRead(stream, c);
        check(read.hasValue() && read.value() == text);
        const auto truncated = stream.str().substr(0, stream.str().size() - 1);
        std::istringstream malformed(truncated);
        check(codec->tryRead(malformed, c).encounteredError());
    }
    std::stringstream invalid;
    const auto strict = tryLengthPrefixedTerminatedString(varuint_index());
    check(strict.value()->tryWrite(invalid, text, c).encounteredError());
    check(invalid.str().empty());
}
