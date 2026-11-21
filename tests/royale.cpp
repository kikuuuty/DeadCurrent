#include "game.hpp"
#include "pilot.hpp"
#include <cstdio>
#include <cstdlib>
using namespace dc;
namespace {
constexpr float tick = 1.f / 120;
void require(bool ok, const char *message) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}
void settle(Game &g) {
    g.tick(tick, {});
    g.tick(tick, {});
}
void clearLine(Game &g) {
    g.player.p = {0, 0, -15};
    g.enemies[0].b.p = {0, 0, -10};
    g.enemies[1].b.p = {0, 0, -6};
    g.enemies[2].b.p = {-16, 3.1f, 0};
    g.enemies[3].b.p = {16, 3.1f, 0};
}
} // namespace
int main() {
    Game g;
    g.start();
    require(g.rules == Rules::Royale && g.enemies.size() == 4, "default five-way round");
    clearLine(g);
    float h = g.enemies[0].hp;
    g.traceShot(2, {0, 1.40f, -6}, {0, 0, -1}, 0, false);
    require(g.enemies[0].hp < h && g.health == 100,
            "NPC ray hits nearest rival rather than tunnelling to player");
    V p = {5.3f, 1.34f, -3};
    g.enemies[0].b.p = {5.3f, 0, 3};
    h = g.enemies[0].hp;
    g.traceShot(2, p, {0, 0, 1}, 0, false);
    require(g.enemies[0].hp == h, "hard cover blocks NPC rounds");
    g.start();
    settle(g);
    Input dash;
    dash.side = 1;
    dash.dodge = true;
    g.tick(tick, dash);
    require(g.dash > 0 && g.dashWait > 1 && dot(g.player.v, g.camera().r) > 17, "player lateral dodge impulse");
    float cd = g.dashWait;
    dash.side = -1;
    g.tick(tick, dash);
    require(dot(g.player.v, g.camera().r) > 10 && g.dashWait < cd, "no repeated dodge during recovery");
    // No revelation through walls. A gunshot can establish approximate memory, never optical contact.
    g.start();
    g.enemies[0].b.p = {5.3f, 0, -3};
    g.enemies[1].b.p = {5.3f, 0, 3};
    g.enemies[0].yaw = 0;
    g.duelAI(g.enemies[0], tick);
    require(g.enemies[0].mind.memory[2].at < 0, "unheard occluded rival unknown");
    g.emit(Sound::Rifle,g.enemies[1].b.p+V{0,1.4f,0},2);
    require(!g.enemies[0].mind.memory[2].visible && g.enemies[0].mind.memory[2].at < 0,
            "sound does not identify the occluded shooter");
    g.start();
    clearLine(g);
    g.fireRayOrBolt(2, {0, 1.40f, -6}, {0, 0, -1}, 0, true);
    require(g.bolts.size() == 1 && g.enemies[0].hp == g.enemies[0].maxHP, "ARC is not instant damage");
    g.enemies[0].b.p.x += 3;
    g.player.p.x += 5;
    for (int k = 0; k < 26; k++)
        g.tick(tick, {});
    require(g.enemies[0].hp == g.enemies[0].maxHP, "moving off a bolt trajectory avoids it");
    g.start();
    g.player.p = {0, 0, -19};
    g.gameTime = Game::closeAt + 43;
    float plate = g.armor;
    g.tick(tick, {});
    require(g.health < 100 && g.armor == plate, "outside the shrinking field costs HP regardless of armor");
    g.player.p = {0, 0, 0};
    g.zoneTick = 0;
    float beforeHealth = g.health;
    g.tick(tick, {});
    require(g.health == beforeHealth, "center of active safe zone is protected");
    int crossfire = 0;
    for (int seed = 11; seed <= 16; seed++) {
        g.rng.state = seed * 18971;
        g.start();
        for (int k = 0; k < 120 * 25 && g.health > 0 && g.mode == Mode::Playing && !g.stats.botHitsBot; k++)
            g.tick(tick, {});
        if (g.health > 0 && g.stats.botHitsBot)
            ++crossfire;
    }
    std::printf("NPC-vs-NPC hits before player elimination: %d/6 live rounds\n", crossfire);
    require(crossfire >= 4, "NPCs fight each other while the player is still alive");
    // Simulate multiple blind-start free-for-alls with the player knocked out.
    // There must be a real NPC winner, not just four survivors frozen on the death screen.
    DuelStats total{};
    for (int seed = 1; seed <= 8; seed++) {
        g.rng.state = seed * 19873;
        g.start();
        g.deal(2, 0, 1000, g.enemies[1].b.p);
        require(g.observing() && g.mode == Mode::Playing && g.table[0].place == 5,
                "continue round after player elimination");
        Input next;
        next.cycle = 1;
        int before = g.watch;
        g.tick(tick, next);
        require(g.watch != before && g.rival(g.watch), "cycle a live spectator target");
        for (int i = 0; i < 120 * 126 && g.mode == Mode::Playing; i++)
            g.tick(tick, {});
        require(g.mode == Mode::Lost && g.winner > 0 && g.remaining == 1 && g.enemies.size() == 1,
                "unique last NPC standing");
        int seen = 0;
        for (auto &s : g.table) {
            require(s.place >= 1 && s.place <= 5, "every entrant has placement");
            seen |= 1 << s.place;
        }
        require(seen == 62 && g.feed.size() == 4, "all placements unique, no respawns or duplicate kills");
        total.dodges += g.stats.dodges;
        total.botFrags += g.stats.botFrags;
        total.botHitsBot += g.stats.botHitsBot;
        total.retargets += g.stats.retargets;
        total.loads += g.stats.loads;
        total.flanks += g.stats.flanks;
        total.covers += g.stats.covers;
        total.collects += g.stats.collects;
        std::printf("seed %d winner %-6s time %.1f NPC kills %d/3 hits %d dodges %d retargets %d\n", seed,
                    callsign(g.winner), g.gameTime, g.stats.botFrags, g.stats.botHitsBot, g.stats.dodges,
                    g.stats.retargets);
    }
    std::printf("8 matches: NPC frags %d, hits %d, dodges %d, target changes %d, reloads %d, flank/cover "
                "decisions %d/%d, pickups %d\n",
                total.botFrags, total.botHitsBot, total.dodges, total.retargets, total.loads, total.flanks,
                total.covers, total.collects);
    require(total.botFrags >= 18 && total.dodges >= 12 && total.retargets >= 8 && total.loads > 0 &&
                total.flanks > 0 && total.covers > 0 && total.collects > 0,
            "tactical activity across independent seeds");
    g.start();
    require(g.feed.empty() && g.remaining == 5 && g.winner < 0 && g.table[0].place == 0 && !g.stats.shots,
            "retry resets contest");
    for (int k = 0; k < 120 * 126 && g.mode == Mode::Playing; k++)
        g.tick(tick, test::pilot(g, k));
    std::printf("player input-only round: place %d, kills %d, time %.1f\n", g.table[0].place, g.kills,
                g.gameTime);
    require(g.mode == Mode::Won && g.table[0].place == 1, "input-only royale win");
}
