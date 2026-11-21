#pragma once
#include "renderer.hpp"
namespace dc::test {
inline void fxPreview(Renderer &renderer, const std::filesystem::path &dir) {
    std::filesystem::create_directories(dir);
    renderer.resize(800, 450);
    Game g;
    g.start();
    g.cfg.v[Vsync] = 0;
    g.player.p = g.previousPosition = {0, 0, -18};
    g.pitch = -.085f;
    g.yaw = 0;
    g.enemies.resize(1);
    auto &e = g.enemies[0];
    e.b.p = e.previousPosition = {0, 0, -13.4f};
    e.yaw = pi;
    e.b.ground = true;
    e.hp = 13;
    e.mind.armor = 0;
    animatePatrol(e, g.world, 1.f / 120);
    Visuals visual;
    UI ui;
    for (int k = 0; k < 420; ++k) {
        g.time += 1.f / 120;
        g.gameTime += 1.f / 120;
        if (k == 23)
            g.traceShot(2, {-2.3f, 1.9f, -16.5f}, unit(V{1.6f, -1.9f, 2.7f}), 1, true);
        if (k == 70) {
            V from = {-2.3f, 1.9f, -16.5f};
            g.traceShot(2, from, unit(V{0, 1.24f, -13.4f} - from), 1, true);
            std::erase_if(g.enemies, [](auto &bot) { return bot.hp <= 0; });
        }
        g.tickEffects(1.f / 120);
        g.sounds.clear();
        if (k % 4)
            continue;
        visual.update(g);
        renderer.render(g, visual, ui, 1.f / 30, dir / (std::to_string(k / 4) + ".bmp"));
    }
}
} // namespace dc::test
