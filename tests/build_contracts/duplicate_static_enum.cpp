#include <lo6rs/static_enum_labels.hpp>
using namespace lo6rs;
enum class Mode { a, b };
#if defined(LO6RS_STATIC_ENUM_DUPLICATE_VALUE)
constexpr StaticEnumLabels bad(std::array{EnumLabel{Mode::a, "a", "A"},
                                          EnumLabel{Mode::a, "b", "B"}});
#elif defined(LO6RS_STATIC_ENUM_DUPLICATE_HUMAN)
constexpr StaticEnumLabels bad(std::array{EnumLabel{Mode::a, "a", "A"},
                                          EnumLabel{Mode::b, "b", "A"}});
#elif defined(LO6RS_STATIC_ENUM_EMPTY_NAME)
constexpr StaticEnumLabels bad(std::array{EnumLabel{Mode::a, "", "A"}});
#elif defined(LO6RS_STATIC_ENUM_EMPTY_LIST)
constexpr StaticEnumLabels bad(std::array<EnumLabel<Mode>, 0>{});
#else
constexpr StaticEnumLabels bad(std::array{EnumLabel{Mode::a, "same", "A"},
                                          EnumLabel{Mode::b, "same", "B"}});
#endif
int main() {
    return static_cast<int>(bad.size());
}
