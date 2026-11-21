#pragma once
#include "game.hpp"
// Deterministic acceptance driver. It feeds the same Input API as the local player;
// it has no write access to actors, inventory or progression.
namespace dc::test {
inline Input pilot(const Game &g, int tick) {
    Input in;
    float best = 1e6f;
    V delta{};
    for (const auto &e : g.enemies) {
        V aim = e.b.p + V{0, e.b.height * .83f, 0}, d = aim - g.eye();
        if (len(d) < best && g.world.sight(g.eye(), aim)) {
            best = len(d);
            delta = d;
        }
    }
    if (best < 1e6f) {
        V d = unit(delta);
        in.turn = std::remainder(std::atan2(d.x, d.z) - g.yaw, 2 * pi);
        in.tilt = std::asin(d.y) - g.pitch - g.kick;
        in.fire = true;
        in.press = tick % 3 == 0;
    }
    if (!g.reserve[g.gun] && !g.mag[g.gun])
        in.cycle = 1;
    if (g.mag[g.gun] < guns[g.gun].cap / 2 && best == 1e6f)
        in.reload = true;
    if (g.rules == Rules::Royale && g.health > 0) {
        V move;
        if (len(flat(g.player.p)) > g.radius() - 3 || best == 1e6f)
            move = unit(-flat(g.player.p));
        else {
            move = unit(cross(unit(flat(delta)), {0, 1, 0})) * ((tick / 94) % 2 ? 1.f : -1.f);
            if (best < 6)
                move = unit(move - unit(flat(delta)) * .6f);
        }
        Frame f = rotation(g.yaw + in.turn);
        in.side = dot(move, f.r);
        in.walk = dot(move, f.f);
        in.dodge = g.hurt > .24f && g.dashWait <= 0;
        in.sprint = best == 1e6f;
        in.weapon = best < 8 && g.mag[2] > 0 ? 2 : 1;
    }
    return in;
}
} // namespace dc::test
