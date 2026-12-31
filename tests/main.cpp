#include "TestFramework.h"

int main(int argc, char** argv) {
    std::cout << std::unitbuf << "Shadowbound core tests\n";   // (a test that never ends is seen by its name missing)
    return test::runAll(argc > 1 ? argv[1] : "");
}
