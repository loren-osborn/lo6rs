#include "stream_components/cases.hpp"
#include <exception>
#include <iostream>

int main() {
    try {
        sections();
        primitive_validation();
        boundaries();
        format_cases();
        collection_boundaries();
        external_sections();
        empty_auxiliary_sections();
        std::cout << "stream component tests passed\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
