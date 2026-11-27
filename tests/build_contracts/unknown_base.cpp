#include "unknown_shared.hpp"
LO6RS_BEGIN_CLASS(split::Base, "Split Base") LO6RS_END_CLASS() struct UnknownSplit : split::Base {
    int action() override {
        return -1;
    }
    LO6RS_DECLARE_CLASS(UnknownSplit, split::Base);
};
LO6RS_BEGIN_CLASS(UnknownSplit, "Unknown Split")
LO6RS_END_CLASS() LO6RS_REGISTER_UNKNOWN(split::Base, UnknownSplit)
