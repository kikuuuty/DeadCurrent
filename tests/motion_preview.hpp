#pragma once
#include "renderer.hpp"
namespace dc::test {
// Opt-in real-renderer review reel. Fixed poses for the camera, fixed-tick
// motion and real player inputs; no screenshots or video in normal play.
inline void motionPreview(Renderer &renderer, const std::filesystem::path &dir) {
    std::filesystem::create_directories(dir);
    renderer.resize(640, 360);
    constexpr float dt = 1.f / 120;
    for (int reel = 0; reel < 4; ++reel) {
        Game g;
        g.start(Rules::Waves);
        g.enemies.resize(1);
        auto &e = g.enemies.front();
        g.previousPosition = g.player.p = {0, 0, -19};
        g.yaw = 0;
        g.pitch = -.05f;
        g.cfg.v[Vsync] = 0;
        g.gun = std::max(0, reel - 1);
        g.mag[g.gun] = g.gun == 1 ? 5 : 2;
        Visuals visual;
        UI clean;
        for (int tick = 0; tick < 480; ++tick) {
            g.gameTime += dt;
            g.time += dt;
            g.previousPosition = g.player.p;
            Input in;
            in.walk = tick < 95 ? .8f : 0;
            in.sprint = tick < 95;
            in.side = tick >= 95 && tick < 150 ? .7f : 0;
            in.dodge = tick == 96;
            in.jump = tick == 165;
            in.ads = tick >= 205 && tick < 260;
            in.fire = tick >= 220 && tick < 260;
            in.reload = tick == 261;
            in.weapon = tick == 449 ? 2 : -1;
            if (reel) {
                in = {};
                in.fire = g.gun == 1 && tick >= 32 && tick < 108;
                in.press = tick == 32 || tick == 132;
                in.reload = tick == 160;
                in.ads = tick >= 386 && tick < 426;
                if (tick == 435) {
                    in.press = true;
                    in.fire = true;
                }
            }
            g.playerTick(dt, in);
            float t = tick * dt;
            e.previousPosition = e.b.p;
            e.b.p = {1.8f * std::sin(t * 3.3f), 0, -14.8f + .65f * std::cos(t * 3.3f)};
            if (!tick)
                e.previousPosition = e.b.p;
            e.b.v = (e.b.p - e.previousPosition) / dt;
            e.b.ground = true;
            e.yaw = pi + .3f * std::sin(t * 2);
            e.mind.pitch = .065f * std::cos(t * 3);
            e.flash = tick % 85 < 9 ? .08f - (tick % 85) * dt : 0;
            animatePatrol(e, g.world, dt);
            if (tick % 5)
                continue;
            visual.update(g);
            if (!reel) {
                V look = e.b.p + V{0, 1.03f, 0}, cam = e.b.p + V{-1.6f, 1.16f, -3.4f};
                visual.camera = {cam, axes(look - cam), .37f};
                for (size_t i = visual.dynamic.size(); i-- > 0;)
                    if (visual.dynamic[i].i.params.z) {
                        visual.dynamic.erase(visual.dynamic.begin() + i);
                        visual.keys.erase(visual.keys.begin() + i);
                    }
            }
            constexpr const char *prefixes[] = {"patrol-", "arc-", "mk41-", "breach-"};
            auto name = std::string(prefixes[reel]) + std::to_string(tick / 5) + ".bmp";
            renderer.render(g, visual, clean, 5 * dt, dir / name);
        }
    }
}
} // namespace dc::test
