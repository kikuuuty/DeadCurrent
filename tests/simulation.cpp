#include "game.hpp"
#include "pilot.hpp"
#include <cstdio>
#include <cstdlib>
using namespace dc;
static void check(bool b, const char *msg) {
    if (!b) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        std::exit(1);
    }
}
int main() {
    Game g;
    g.start(Rules::Waves);
    constexpr float dt = 1.f / 120;
    check(g.enemies.size() == 3, "first wave");
    Body b;
    b.p = {0, .01f, -18};
    b.v = {0, -80, 0};
    g.world.move(b, .1f);
    check(b.ground && b.p.y > -.02f, "capsule floor");
    b.v = {0, 0, -85};
    g.world.move(b, .4f);
    check(b.p.z > -25.55f, "high-speed wall");
    b = Body{};
    b.p = {16, 0, -18};
    for (int i = 0; i < 320; i++) {
        b.v = {0, b.v.y - 22 * dt, 6};
        g.world.move(b, dt);
    }
    check(b.p.y > 3.f, "stairs");
    auto route = g.world.path({0, 0, -20}, {16, 3.1f, 0});
    check(!route.empty() && len(route.back() - V{16, 3.1f, 0}) < 1, "gallery navigation");
    for (int i = 0; i < 3; i++) {
        g.gun = i;
        int m = g.mag[i];
        g.shoot();
        check(g.mag[i] == m - 1, "fire");
        g.cool = 0;
        Input in;
        in.reload = true;
        g.tick(dt, in);
        for (int k = 0; k < 240; k++)
            g.tick(dt, {});
        check(g.mag[i] == m, "reload");
    }
    g.armor = 1;
    g.take(0);
    check(g.armor == 56 && g.items[0].timer > 0, "armor pickup");
    g.damage(1000, {});
    check(g.mode == Mode::Lost, "loss");
    g.start(Rules::Waves);
    check(g.health == 100 && g.kills == 0, "retry");
    for (int w = 1; w <= Game::waves; w++) {
        check(g.wave == w, "wave order");
        for (auto &e : g.enemies)
            e.hp = 0;
        for (int i = 0; i < 320 && g.wave == w && g.mode == Mode::Playing; i++)
            g.tick(dt, {});
    }
    check(g.mode == Mode::Won, "victory");
    g.start(Rules::Waves);
    for (int i = 0; i < 120 * 180 && g.mode == Mode::Playing; i++)
        g.tick(dt, {});
    check(g.mode == Mode::Lost, "AI locomotion and attack");
    // Full encounter with normal input only: engage visible targets, let the rest close,
    // and switch to another weapon when the current stock runs dry.
    g.start(Rules::Waves);
    for (int i = 0; i < 120 * 320 && g.mode == Mode::Playing; i++)
        g.tick(dt, test::pilot(g, i));
    std::printf("Input-only encounter: wave=%d kills=%d hp=%.0f seconds=%.1f\n", g.wave, g.kills, g.health,
                g.gameTime);
    if (g.mode != Mode::Won)
        for (auto &e : g.enemies)
            std::printf("id %d act %d pos %.2f %.2f %.2f goal %.2f %.2f %.2f route %zu/%zu\n", e.id, (int)e.mind.move,
                        e.b.p.x, e.b.p.y, e.b.p.z, e.dest.x, e.dest.y, e.dest.z, e.waypoint, e.route.size());
    check(g.mode == Mode::Won && g.kills == 21, "input-only four-wave clear");
    // Hold the trigger for 0.6 s: only the rifle should keep discharging.
    for (int slot = 0; slot < 3; slot++) {
        g.start(Rules::Waves);
        Input select;
        select.weapon = slot;
        g.tick(dt, select);
        for (int i = 0; i < 45; i++)
            g.tick(dt, {});
        Input fire;
        fire.ads = true;
        fire.fire = true;
        for (int i = 0; i < 72; i++) {
            fire.press = i == 0;
            g.tick(dt, fire);
        }
        check(g.aim > .98f, "ADS convergence");
        check(slot == 1 ? g.mag[slot] < guns[slot].cap - 4 : g.mag[slot] == guns[slot].cap - 1,
              "trigger semantics");
    }
    g.start(Rules::Waves);
    g.player.p = g.items[2].p;
    g.reserve[2] = 0;
    g.tick(dt, {});
    check(g.reserve[2] > 0 && g.items[2].timer > 0, "proximity ammo pickup");
    g.start(Rules::Waves);
    g.tick(dt, {});
    Input jump;
    jump.jump = true;
    jump.walk = 1;
    g.tick(dt, jump);
    check(g.player.v.y > 0 && !g.player.ground, "jump launch");
    float peak = 0;
    for (int i = 0; i < 150; i++) {
        g.tick(dt, {});
        peak = std::max(peak, g.player.p.y);
    }
    check(g.player.ground && peak > 1, "jump landing");
    std::puts("Simulation checks passed.");
}
