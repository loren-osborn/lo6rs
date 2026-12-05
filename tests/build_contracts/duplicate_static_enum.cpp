#include <lo6rs/static_enum_labels.hpp>
using namespace lo6rs;
enum class Mode { a, b };
#if defined(LO6RS_STATIC_ENUM_DUPLICATE_VALUE)
constexpr CStaticEnumLabels bad(std::array{CEnumLabel{Mode::a, "a", "A"},
                                          CEnumLabel{Mode::a, "b", "B"}});
#elif defined(LO6RS_STATIC_ENUM_DUPLICATE_HUMAN)
constexpr CStaticEnumLabels bad(std::array{CEnumLabel{Mode::a, "a", "A"},
                                          CEnumLabel{Mode::b, "b", "A"}});
#elif defined(LO6RS_STATIC_ENUM_EMPTY_NAME)
constexpr CStaticEnumLabels bad(std::array{CEnumLabel{Mode::a, "", "A"}});
#elif defined(LO6RS_STATIC_ENUM_EMPTY_LIST)
constexpr CStaticEnumLabels bad(std::array<CEnumLabel<Mode>, 0>{});
#else
constexpr CStaticEnumLabels bad(std::array{CEnumLabel{Mode::a, "same", "A"},
                                          CEnumLabel{Mode::b, "same", "B"}});
#endif
int main() {
    return static_cast<int>(bad.size());
}
