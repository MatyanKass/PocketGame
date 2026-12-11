#include "test.h"
#include "core/save.h"

int main(int argc, char** argv) {
    pg::setSaveDir("/tmp/pg_test_saves");
    std::string only = argc > 1 ? argv[1] : "";
    int run = 0;
    for (auto& t : testRegistry()) {
        if (!only.empty() && std::string(t.name).find(only) == std::string::npos) continue;
        int before = testFailures();
        std::printf("[ RUN ] %s\n", t.name);
        t.fn();
        std::printf("[ %s ] %s\n", testFailures() == before ? " OK " : "FAIL", t.name);
        ++run;
    }
    std::printf("%d tests, %d failed checks\n", run, testFailures());
    return testFailures() ? 1 : 0;
}
