#include <lo6rs/static_enum_labels.hpp>
using namespace lo6rs;
enum class Mode { A, B };
#if defined(LO6RS_STATIC_ENUM_DUPLICATE_VALUE)
constexpr CStaticEnumLabels BAD(std::array{CEnumLabel{Mode::A, "a", "A"},
                                           CEnumLabel{Mode::A, "b", "B"}});
#elif defined(LO6RS_STATIC_ENUM_DUPLICATE_HUMAN)
constexpr CStaticEnumLabels BAD(std::array{CEnumLabel{Mode::A, "a", "A"},
                                           CEnumLabel{Mode::B, "b", "A"}});
#elif defined(LO6RS_STATIC_ENUM_EMPTY_NAME)
constexpr CStaticEnumLabels BAD(std::array{CEnumLabel{Mode::A, "", "A"}});
#elif defined(LO6RS_STATIC_ENUM_EMPTY_LIST)
constexpr CStaticEnumLabels BAD(std::array<CEnumLabel<Mode>, 0>{});
#else
constexpr CStaticEnumLabels BAD(std::array{CEnumLabel{Mode::A, "same", "A"},
                                           CEnumLabel{Mode::B, "same", "B"}});
#endif
int main() {
    return static_cast<int>(BAD.size());
}
