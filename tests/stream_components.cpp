#include "stream_components/fixture.hpp"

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
