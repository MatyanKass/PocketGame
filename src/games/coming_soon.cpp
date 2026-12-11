// PocketGames — planned games shown greyed out in the launcher. Copyright (c) 2026 MatyanKass. Apache-2.0.
#include "../core/game.h"

namespace pg {
static std::unique_ptr<Game> none() { return nullptr; }
PG_REGISTER_GAME(regSoon2, "polydash", "Poly Dash", "ритм-раннер", Tier::Flagship, pal::red, none, true, 4);
PG_REGISTER_GAME(regSoon3, "fluxrun", "Flux Run", "паркур", Tier::Flagship, pal::blue, none, true, 5);
PG_REGISTER_GAME(regSoon4, "chess2", "Шахматы", "вдвоём на одном экране", Tier::Duo, pal::dark, none, true, 1);
PG_REGISTER_GAME(regSoon5, "hockey", "Аэрохоккей", "вдвоём на одном экране", Tier::Duo, pal::teal, none, true, 2);
}
