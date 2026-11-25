#include <lorrs/backends/ncurses.hpp>
#include <iostream>
struct Sample:lorrs::CObject {int value=10;LORRS_DECLARE_CLASS(Sample,lorrs::CObject);};
LORRS_BEGIN_CLASS(Sample,"Sample") LORRS_PROPERTY(value,"Value",lorrs::integer_type<int>(0,100)); LORRS_END_CLASS()
int main(){try{Sample s;lorrs::editor::NcursesBackend backend;lorrs::editor::Session session(&backend);session.select(s);session.present();std::cout<<"NCURSES_VALUE="<<s.value<<'\n';return s.value==42?0:1;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
