#include "check.h"

// Runs all tests, or those whose name contains the first argument.
int main(int argc, char** argv) {
    std::cout << std::unitbuf; // a crash must not swallow which test it was
    std::string_view filter = argc > 1 ? argv[1] : "";
    int              run = 0, failed = 0;
    for (auto const& test : check::tests) {
        if (!std::string_view(test.name).contains(filter)) continue;
        std::cout << test.name << "\n";
        int before = check::failures;
        test.run();
        ++run;
        if (check::failures != before) ++failed;
    }
    std::cout << run << " tests, " << check::checks << " checks, " << failed << " tests failed\n";
    return failed != 0 || run == 0;
}
