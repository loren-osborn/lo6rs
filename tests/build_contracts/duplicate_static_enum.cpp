#include <lorrs/static_enum.hpp>
using namespace lorrs;
enum class Mode {a,b};
#if defined(LORRS_STATIC_ENUM_DUPLICATE_VALUE)
constexpr StaticEnumLabels bad(std::array{EnumLabel{Mode::a,"a","A"},EnumLabel{Mode::a,"b","B"}});
#elif defined(LORRS_STATIC_ENUM_DUPLICATE_HUMAN)
constexpr StaticEnumLabels bad(std::array{EnumLabel{Mode::a,"a","A"},EnumLabel{Mode::b,"b","A"}});
#elif defined(LORRS_STATIC_ENUM_EMPTY_NAME)
constexpr StaticEnumLabels bad(std::array{EnumLabel{Mode::a,"","A"}});
#elif defined(LORRS_STATIC_ENUM_EMPTY_LIST)
constexpr StaticEnumLabels bad(std::array<EnumLabel<Mode>,0>{});
#else
constexpr StaticEnumLabels bad(std::array{EnumLabel{Mode::a,"same","A"},EnumLabel{Mode::b,"same","B"}});
#endif
int main(){return static_cast<int>(bad.size());}
