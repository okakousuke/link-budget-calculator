#include <iostream>

#include "test_support.hpp"

int main() {
    int executed = 0;
    for (const lbct::TestCase& test : lbct::registry()) {
        const int before = lbct::failure_count();
        test.fn();
        ++executed;
        std::cout << (lbct::failure_count() == before ? "[PASS] " : "[FAIL] ") << test.name
                  << "\n";
    }
    std::cout << executed << " test(s), " << lbct::failure_count() << " failure(s)\n";
    if (executed == 0) {
        return 1;
    }
    return lbct::failure_count() == 0 ? 0 : 1;
}
