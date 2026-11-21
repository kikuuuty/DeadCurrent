#include "brain.hpp"
#include "pilot.hpp"
#include <cstdio>
#include <cstdlib>
using namespace dc;
namespace {
constexpr float dt = 1.f / 120;
void check(bool ok, const char *what) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}
void room(Game &g, Rules r) {
    g.start(r);
    g.enemies.resize(1);
    g.enemies[0].b.p = {0, 0, -7};
    g.enemies[0].yaw = 0;
    g.player.p = {0, 0, 7};
    g.enemies[0].mind.aimPoint = {0, 1.4f, 4};
    g.world.solids.push_back({{-22, 0, -.3f}, {22, 6, .3f}});
}
void isolation() {
    for (auto rules : {Rules::Waves, Rules::Royale})
        for (int skill = 0; skill < 3; skill++) {
            Game a;
            room(a, rules);
            Game b = a;
            b.player.p = {8, 2, 10};
            b.player.v = {-8, 4, 0};
            b.yaw = 2.6f;
            b.health = 7;
            b.items[2].timer = 9;
            a.cfg.v[NpcSkill] = b.cfg.v[NpcSkill] = (float)skill;
            for (int k = 0; k < 160; k++) {
                a.gameTime = b.gameTime = k * dt;
                a.duelAI(a.enemies[0], dt);
                b.duelAI(b.enemies[0], dt);
                auto &x = a.enemies[0];
                auto &y = b.enemies[0];
                check(x.mind.target == -1 && y.mind.target == -1 && x.mind.memory[0].at < 0 &&
                          y.mind.memory[0].at < 0,
                      "hidden and silent player unidentified");
                check(len(x.b.p - y.b.p) < 1e-6f && x.mind.intent == y.mind.intent &&
                          x.mind.move == y.mind.move && x.mind.goalPad == y.mind.goalPad &&
                          len(x.dest - y.dest) < 1e-6f && len(x.mind.aimPoint - y.mind.aimPoint) < 1e-6f,
                      "hidden position/health/aim/item changes do not affect policy");
            }
        }
    Game g;
    room(g, Rules::Royale);
    auto &e = g.enemies[0];
    V ear = e.b.p + V{0, 1.4f, 0}, far = {0, 1.4f, 16};
    check(acoustics(g.world, far, ear, {1, 0, 0}, Sound::Rifle).gain == 0, "inaudible behind wall");
    g.emit(Sound::Rifle, far, 0, true);
    check(e.mind.heard.at < 0, "inaudible sound cannot cue a bot");
    g.emit(Sound::Rifle, {3, 1.4f, -9}, 0, true);
    check(e.mind.heard.at >= 0 && e.mind.memory[0].at < 0 && e.mind.heard.bearing.y == 0,
          "anonymous audible direction");
    auto copy = g;
    g.deal(0, e.id, 13, {3, 2, 12});
    copy.deal(2, e.id, 13, {6, 6, 31});
    check(len(e.mind.hitBearing.bearing - copy.enemies[0].mind.hitBearing.bearing) < .001f &&
              e.mind.memory[0].at < 0 && copy.enemies[0].mind.memory[2].at < 0,
          "hit yields only a direction");
    g.world.solids.pop_back();
    e.b.p = {0, 0, 0};
    g.player.p = {0, 0, -3};
    e.yaw = 0;
    sampleScene(g, e);
    check(!e.mind.memory[0].visible, "no rear detection even at close range");
    g.player.p = {0, 0, 5};
    g.player.v = {9, 0, 0};
    sampleScene(g, e);
    check(e.mind.memory[0].visible && len(e.mind.memory[0].velocity) == 0,
          "single glimpse does not reveal velocity");
    // A static opaque decoration, even when it is not a movement collider.
    g.world.visionBlocks.push_back({{-1, 0, 2}, {1, 3, 2.2f}});
    sampleScene(g, e);
    check(!e.mind.memory[0].visible, "opaque decoration blocks identification");
    e.b.p = {0, 0, 9};
    g.gameTime = 1;
    sampleScene(g, e);
    check(e.mind.pads[2].state == PadMemory::Present, "pad seen");
    e.yaw = pi;
    g.items[2].timer = 7;
    sampleScene(g, e);
    check(e.mind.pads[2].state == PadMemory::Present && e.mind.pads[2].due < 0,
          "unwitnessed pickup remains unknown");
    e.yaw = 0;
    sampleScene(g, e);
    check(e.mind.pads[2].state == PadMemory::Empty && e.mind.pads[2].due < 0,
          "empty pad does not reveal countdown");
    g.items[2].timer = 0;
    sampleScene(g, e);
    g.gameTime = 2;
    g.items[2].timer = 11;
    sampleScene(g, e);
    check(std::abs(e.mind.pads[2].due - 13.f) < .001f, "witnessed pickup gives predicted respawn time");
}
void strategy() {
    Game g;
    g.start();
    auto &e = g.enemies[0];
    e.b.p = {0, 0, 10};
    e.yaw = 0;
    e.cool = 1;
    auto &m = e.mind;
    m.armor = 100;
    m.mags[1] = 0;
    m.ammo[1] = 64;
    m.weapon = 1;
    m.weaponLock = 10;
    m.pressure = 1.5f;
    m.memory[0] = {{0, 0, 17}, {}, 1, 1, 0, true};
    ArenaView a{g.world, 1, 34, true, skills[1]};
    thinkAndSteer(a, e, dt, true);
    check(m.intent == Intent::Refit && m.routine.length >= 2 && m.move == Move::Break,
          "utility selects refit, GOAP plans break then reload");
    m.memory[0].visible = false;
    a.now += .2f;
    thinkAndSteer(a, e, dt, true);
    check(m.intent == Intent::Refit && m.move == Move::Reload,
          "observed cover completes a step without abandoning refit");
    e = Enemy{};
    e.b.p = {-10, 0, -11};
    e.mind.armor = 1;
    e.mind.pads[3].state = PadMemory::Present;
    e.mind.pads[3].observed = a.now;
    thinkAndSteer(a, e, dt, true);
    check(e.mind.intent == Intent::Recover && e.mind.goalPad == 3, "utility chooses nearby armor");
    e.mind.pads[3].state = PadMemory::Empty;
    e.mind.pads[3].inView = true;
    e.mind.pads[3].due = a.now + 17;
    a.now += .2f;
    thinkAndSteer(a, e, dt, true);
    check(e.mind.intent != Intent::Recover || e.mind.goalPad != 3,
          "witnessed unavailable objective is abandoned");
}
struct Result {
    float first = 0, reacquire = 0;
};
Result tracking(int tier) {
    // Same observations/weapon/initial pose. Target sidesteps across the central lane.
    Game g;
    Enemy e;
    e.id = 1;
    e.duelist = true;
    e.b.p = {0, 0, -9};
    auto &m = e.mind;
    m.weapon = 1;
    m.armor = 100;
    m.weaponLock = 10;
    m.aimPoint = {0, 1.45f, 4};
    auto profile = skills[tier];
    float next = 0, last = 0;
    Result r{};
    for (int k = 0; k < 360; k++) {
        float now = .01f + k * dt;
        bool noticed = now >= next;
        float dx = now < 1.0f ? 0 : 3.2f;
        if (noticed) {
            auto &c = m.memory[0];
            c.visible = true;
            c.at = c.seenAt = now;
            c.acquired = .01f;
            c.pos = {dx, 0, 4};
            next = now + profile.sample;
        }
        auto cmd = thinkAndSteer({g.world, now, 34, true, profile}, e, dt, noticed);
        if (cmd.burst && r.first == 0)
            r.first = now;
        V actual = unit(V{dx, 1.35f, 4} - (e.b.p + V{0, e.b.height * .77f, 0}));
        if (now >= 1 && dot(actual, forward(e.yaw, m.pitch)) > .99975f && last < now && r.reacquire == 0)
            r.reacquire = now - 1;
        last = now;
    }
    return r;
}
} // namespace
int main() {
    isolation();
    strategy();
    Result a = tracking(0), b = tracking(1), c = tracking(2);
    std::printf("Identical acquisition / retarget drill (seconds): rookie %.3f / %.3f, regular %.3f / %.3f, "
                "veteran %.3f / %.3f\n",
                a.first, a.reacquire, b.first, b.reacquire, c.first, c.reacquire);
    check(a.first > b.first && b.first > c.first && c.first > 0 && a.reacquire > b.reacquire &&
              b.reacquire > c.reacquire && c.reacquire > 0,
          "skill changes reaction and retarget tracking");
    for (int tier = 0; tier < 3; tier++) {
        int picks = 0, frags = 0, pilotWins = 0, supplyStarted = 0, supplyCompleted = 0;
        float elapsed = 0;
        for (int seed = 1; seed <= 8; seed++) {
            Game g;
            g.cfg.v[NpcSkill] = (float)tier;
            g.rng.state = seed * 19873;
            g.start();
            g.deal(2, 0, 1000, g.enemies[1].b.p);
            int trips[entrants]{}, done[entrants]{};
            for (int k = 0; k < 126 * 120 && g.mode == Mode::Playing; k++) {
                g.tick(dt, {});
                for (auto &e : g.enemies) {
                    trips[e.id] = e.mind.supplyTrips;
                    done[e.id] = e.mind.recoveries;
                }
            }
            check(g.remaining == 1 && g.winner > 0, "every skill finishes matches");
            frags += g.stats.botFrags;
            picks += g.stats.collects;
            elapsed += g.gameTime;
            for (int id = 1; id < entrants; id++) {
                supplyStarted += trips[id];
                supplyCompleted += done[id];
            }
            g.rng.state = seed * 19873;
            g.start();
            for (int k = 0; k < 126 * 120 && g.mode == Mode::Playing; k++)
                g.tick(dt, test::pilot(g, k));
            check(g.remaining == 1, "pilot match finishes");
            pilotWins += g.winner == 0;
        }
        std::printf("tier %d / same 8 seeds: mean bot-only duration %.1fs, combat eliminations %d/24, pickups "
                    "%d, supply goals completed %d/%d, scripted player wins %d/8\n",
                    tier, elapsed / 8, frags, picks, supplyCompleted, supplyStarted, pilotWins);
    }
}
