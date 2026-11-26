#include "unknown_shared.hpp"
LORRS_BEGIN_CLASS(split::Base,"Split Base") LORRS_END_CLASS()
struct UnknownSplit:split::Base{int action()override{return -1;} LORRS_DECLARE_CLASS(UnknownSplit,split::Base);};
LORRS_BEGIN_CLASS(UnknownSplit,"Unknown Split") LORRS_END_CLASS()
LORRS_REGISTER_UNKNOWN(split::Base,UnknownSplit)
