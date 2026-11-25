#include "registered.hpp"
LORRS_BEGIN_CLASS(sample::Parent,"Parent") LORRS_PROPERTY(value,"Value",lorrs::value_type<Custom>()); LORRS_END_CLASS()
int main(){return lorrs::class_registry().empty();}
