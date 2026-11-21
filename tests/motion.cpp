#include "game.hpp"
#include <cstdio>
#include <cstdlib>
using namespace dc;
namespace {
void check(bool ok, const char *message) {
    if (!ok) {
        std::fprintf(stderr, "%s\n", message);
        std::exit(1);
    }
}
constexpr float dt = 1.f / 120;
} // namespace
int main() {
    Game g;
    for (int type = 0; type < 3; ++type) {
        Enemy e;
        e.type = type;
        e.id = type + 1;
        e.b.ground = true;
        e.previousPosition = e.b.p = {0, 0, -15};
        animatePatrol(e, g.world, dt);
        int plants = 0, contacts = 0;
        float height = 0;
        for (int k = 0; k < 160; ++k) {
            e.previousPosition = e.b.p;
            e.b.p.x += (k < 80 ? 1 : -1) * 5.f * dt;
            auto before = e.motion.feet;
            animatePatrol(e, g.world, dt);
            for (int j = 0; j < type + 2; ++j) {
                auto &f = e.motion.feet[j];
                height = std::max(height, f.p.y);
                if (before[j].swinging && !f.swinging)
                    ++contacts;
                if (!before[j].swinging && !f.swinging) {
                    check(len(f.p - before[j].p) < .00001f, "loaded foot slid during strafe");
                    check(f.p.y >= 0 && f.p.y < .11f, "stance sole is not on the floor");
                    ++plants;
                }
            }
        }
        check(plants > 80 && contacts >= 4 && height > .16f, "missing load/swing cycle");
    }
    g.start();
    Input in;
    in.walk = 1;
    in.sprint = true;
    for (int i = 0; i < 60; ++i) {
        g.previousPosition = g.player.p;
        g.playerTick(dt, in);
    }
    check(g.carry.pose.angles.y < -.1f, "sprint should lower weapon");
    in = {};
    in.ads = true;
    for (int i = 0; i < 180; ++i) {
        g.previousPosition = g.player.p;
        g.playerTick(dt, in);
    }
    check(len(g.carry.pose.angles) + len(g.carry.pose.offset) < .001f, "ADS should recover to steady sight");
    for (int slot = 0; slot < 3; ++slot) {
        g.start();
        g.gun = slot;
        in = {};
        in.fire = in.press = true;
        g.playerTick(dt, in);
        check(g.mag[slot] == guns[slot].cap - 1 && g.carry.firedGun == slot && g.carry.shotAge == 0,
              "recoil must start on a real shot");
        in = {};
        float peak = 0;
        for (int i = 0; i < 120; ++i) {
            g.playerTick(dt, in);
            peak = std::max(peak, g.carry.blow.x);
        }
        check(peak > .02f && len(g.carry.blow) < .001f, "shot must rise then settle between bursts");
        in.reload = true;
        g.playerTick(dt, in);
        check(g.reload > 0 && g.carry.reloadCount[slot] == 1, "one magazine handoff per reload");
        in = {};
        auto seat = static_cast<Sound>(int(Sound::CellSeat) + slot);
        auto lock = static_cast<Sound>(int(Sound::CellLock) + slot);
        std::vector<Sound> contacts;
        while (g.reload > 0) {
            g.sounds.clear();
            g.playerTick(dt, in);
            for (auto &n : g.sounds)
                if (n.sound >= Sound::Unlatch)
                    contacts.push_back(n.sound);
        }
        check(contacts == std::vector<Sound>{Sound::Unlatch, seat, lock},
              "one release, seat and lock, in order");
        check(g.mag[slot] == guns[slot].cap, "reload completes at weapon timing");
        --g.mag[slot];
        in.reload = true;
        g.playerTick(dt, in);
        in = {};
        while (g.reload > guns[slot].reload * .65f)
            g.playerTick(dt, in);
        g.sounds.clear();
        g.switchGun((slot + 1) % 3);
        for (int i = 0; i < 240; ++i)
            g.playerTick(dt, in);
        for (auto &n : g.sounds)
            check(n.sound != seat && n.sound != lock, "cancelled contact must be silent");
        check(g.mag[slot] == guns[slot].cap - 1, "cancelled reload cannot award ammo");
    }
}
