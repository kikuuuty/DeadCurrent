#include "game.hpp"
#include <cstdlib>
#include <cstdio>
using namespace dc;
namespace {
void check(bool x, const char *msg) {
    if (!x) {
        std::fprintf(stderr, "%s\n", msg);
        std::exit(1);
    }
}
int count(const Game &g, FxKind kind) {
    return int(std::count_if(g.effects.begin(), g.effects.end(), [&](auto &e) { return e.kind == kind; }));
}
} // namespace
int main() {
    Game g;
    g.start();
    g.player.p = {0, 0, -20};
    for (auto &e : g.enemies)
        e.b.p = {15, 3, -6};
    g.traceShot(0, {0, 2, -10}, {0, -1, 0}, 1, true);
    check(count(g, FxKind::Dust) > 0 && count(g, FxKind::Mark) == 1 && !count(g, FxKind::Spark),
          "concrete hit must release dust, not metal sparks");
    g.effects.clear();
    g.traceShot(0, {5.3f, 1, -4}, {0, 0, 1}, 1, true);
    check(count(g, FxKind::Spark) > 0 && count(g, FxKind::Tracer) == 1,
          "metal hit has reflected sparks and one optical streak");
    for (const auto &e : g.effects)
        if (e.kind == FxKind::Spark)
            check(e.v.z < 0, "sparks must leave the face");
    auto id = g.enemies.front().id;
    g.deal(0, id, 1000, g.player.p);
    check(!g.body(id) && g.remaining == 4 && g.wrecks.size() == 1,
          "wreck remains visible but cannot be targeted");
    g.deal(0, id, 1000, g.player.p);
    int pops = 0, explosions = 0;
    for (int k = 0; k < 540; ++k) {
        g.sounds.clear();
        g.tickEffects(1.f / 120);
        for (auto n : g.sounds) {
            pops += n.sound == Sound::JointPop;
            explosions += n.sound == Sound::CoreBurst;
        }
        if (k == 100)
            check(pops == 2 && !explosions && g.wrecks.size() == 1, "two joint failures before core rupture");
        if (k == 130)
            check(explosions == 1 && g.wrecks.empty() && count(g, FxKind::Shard) > 5,
                  "final blast releases real geometry");
    }
    check(g.effects.empty() && g.kills == 1 && g.remaining == 4 && explosions == 1,
          "cosmetic tail expires without scoring twice");
    g.start(Rules::Waves);
    g.player.p = {0, 0, -15};
    g.yaw = g.pitch = 0;
    auto &bot = g.enemies.front();
    bot.b.p = {0, 0, -12};
    bot.hp = 1;
    g.shoot();
    check(bot.hp <= 0 && g.wrecks.size() == 1, "classic weapon kills retain a wreck too");
    g.start();
    check(g.wrecks.empty() && g.effects.empty(), "rematch clears wrecks and debris");
}
