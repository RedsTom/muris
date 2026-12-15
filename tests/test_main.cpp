#include "test_framework.hpp"

int main() {
    int passed = 0;
    for (const auto& c : test::cases()) {
        const int before = test::failures();
        c.fn();
        if (test::failures() == before) {
            ++passed;
            std::printf("ok   %s\n", c.name);
        } else {
            std::printf("FAIL %s\n", c.name);
        }
    }
    std::printf("\n%d/%zu tests passed, %d failure(s)\n",
                passed, test::cases().size(), test::failures());
    return test::failures() == 0 ? 0 : 1;
}
