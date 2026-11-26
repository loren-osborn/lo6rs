#include <lorrs/backends/ncurses.hpp>
#include <iostream>
using namespace lorrs;
using Row=std::vector<int>;using Matrix=std::vector<Row>;
struct Sample:CObject {Matrix rows{{1,2},{3,4}};LORRS_DECLARE_CLASS(Sample,CObject);};
LORRS_BEGIN_CLASS(Sample,"Sample") LORRS_PROPERTY(rows,"Rows",sequence_type<Row>(sequence_type<int>(integer_type<int>(0,10)))); LORRS_END_CLASS()
int main(){try{Sample s;editor::NcursesBackend backend;editor::Session session(&backend);session.select(s);session.present();if(s.rows!=Matrix({{1,7},{5,3,4},{9,10}}))return 1;std::cout<<"NCURSES_COLLECTIONS=PASS\n";return 0;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
