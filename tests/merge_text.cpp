#include "merge_text/cases.hpp"
#include <exception>
#include <iostream>

int main() {
    try {
        roundtrip();
        opaque_layout();
        independent_edits();
        unknown_classes();
        narrowing();
        population();
        rejection_cases();
        std::cout << "merge text tree PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
