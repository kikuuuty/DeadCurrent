#pragma once
#include "game.hpp"
namespace dc {
// Deliberately no Game/actors/items in the policy interface. The map is static.
struct Ability {
    float sample, reaction, turn, tracking, lead;
};
inline constexpr Ability skills[] = {
    {.30f, .46f, 2.65f, 3.9f, .54f}, {.20f, .29f, 3.85f, 5.9f, .77f}, {.125f, .16f, 5.9f, 9.6f, .95f}};
struct ArenaView {
    const World &map;
    float now, radius;
    bool royale;
    Ability skill;
};
struct Motor {
    V walk{}, dodge{}, shot{};
    bool burst = false, load = false, jump = false;
    int pickup = -1;
};
struct Acoustic {
    float gain, pan;
};
Acoustic acoustics(const World &, V source, V listener, V right, Sound);
void sampleScene(const Game &, Enemy &);
void rememberHit(Enemy &, V incoming, float now);
Motor thinkAndSteer(const ArenaView &, Enemy &, float dt, bool sampled);
} // namespace dc
