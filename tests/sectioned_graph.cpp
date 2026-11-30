#include "sectioned_graph/fixture.hpp"

int main() try {
    parameterized_test();
    dictionary_test();
    sectioned_test();
    std::cout << "sectioned graph: pass\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
