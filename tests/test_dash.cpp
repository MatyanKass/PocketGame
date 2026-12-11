#include "test.h"
#include "games/polydash/polydash_sim.h"
using namespace pg::dash;

TEST(polydash_levels_are_rectangular_and_solvable) {
    for (const Level& L : levels()) {
        for (auto& r : L.rows) CHECK(int(r.size()) == L.width);
        int best = 0;
        bool ok = solvable(L, &best);
        std::printf("    %-10s width %d: %s (reached column %d)\n", L.name.c_str(), L.width, ok ? "solvable" : "STUCK", best);
        CHECK(ok);
    }
}
