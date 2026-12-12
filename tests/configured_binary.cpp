#include "configured_binary/cases.hpp"
#include <exception>
#include <iostream>

int main() {
    try {
        graph_and_schema();
        independent_field_boundaries();
        composition();
        tree_and_errors();
        independent_header();
        recover_known_tree_fields();
        recover_known_graph_fields();
        recover_bounded_objects_and_forests();
        dynamic_properties();
        std::cout << "configured binary: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
