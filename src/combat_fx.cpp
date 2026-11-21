#include "game.hpp"
namespace dc {
namespace {
constexpr V ember{1, .36f, .064f}, soot{.145f, .13f, .118f}, stone{.47f, .45f, .39f};
V scatter(Rng &r) {
    return {r.range(-1, 1), r.range(-1, 1), r.range(-1, 1)};
}
void add(Game &g, FxKind kind, V p, V v, V color, float life, float size, V axis = {},
         Mesh mesh = Mesh::Greave) {
    if (g.effects.size() >= 1400)
        return;
    g.effects.push_back({p, v, color, 0, life, size, kind, g.fxRandom.f(), axis, mesh});
}
void jet(Game &g, V p, V n, int count, float speed) {
    auto &r = g.fxRandom;
    for (int i = 0; i < count; ++i) {
        V v = unit(n + scatter(r) * .85f) * r.range(.28f, 1.25f) * speed;
        add(g, FxKind::Spark, p, v, ember, r.range(.13f, .54f), r.range(.006f, .019f));
    }
}
void rupture(Game &g, const Wreck &w, bool final) {
    // Reserve the short core burst even if a sustained firefight filled the pool.
    if(final && g.effects.size()>1300)
        g.effects.erase(g.effects.begin(),g.effects.begin()+(g.effects.size()-1300));
    auto &r = g.fxRandom;
    float side = w.stage % 2 ? -1.f : 1.f;
    V joint = w.stage == 1 ? V{side * .31f, .40f, .10f} : V{side * .28f, 1.31f, .12f};
    if (w.stage == 1 && w.rig.motion.initialized) {
        const auto &rig = w.rig;
        Frame frame = rotation(rig.yaw);
        V pole = rig.type == 1 ? V{-.85f, 0, .53f} : V{-.23f, 0, 1};
        V hock = (rig.motion.feet[1].p - rig.b.p) / (rig.b.height / 1.95f) +
                 rotation(rig.motion.pose.pelvisYaw).apply(V{0, .24f, 0} - pole * .15f);
        joint = {dot(frame.r, hock), hock.y, dot(frame.f, hock)};
    }
    V p = wreckPoint(w, final ? V{0, 1.18f, 0} : joint);
    V outward = final ? V{0, .6f, 0} : wreckTilt(w).apply({side, .22f, .15f});
    jet(g, p, outward, final ? 40 : 12, final ? 12.f : 6.5f);
    add(g, FxKind::Flash, p, {}, final ? V{1, .53f, .18f} : V{1, .72f, .38f}, final ? .18f : .075f,
        final ? 1.3f : .32f);
    for (int i = 0; i < (final ? 12 : 3); ++i) {
        V d = scatter(r);
        d.y = std::abs(d.y) + .23f;
        float spread = final ? .5f : .14f;
        add(g, FxKind::Flame, p + d * spread, d * r.range(.5f, 2.8f), ember, r.range(.15f, final ? .45f : .24f),
            spread * r.range(.68f, 1.2f));
        add(g, FxKind::Dust, p + d * (spread * .72f), d * r.range(.45f, 1.8f), soot, r.range(.85f, 1.9f),
            spread * r.range(.54f, 1.1f));
    }
    const Mesh scrap[] = {Mesh::Greave, Mesh::Mantlet, Mesh::Bellows, Mesh::Talon, Mesh::Visor, Mesh::HeatCage};
    for (int i = 0; i < (final ? 14 : 2); ++i) {
        V d = scatter(r);
        d.y = std::abs(d.y) + .23f;
        V tint = i % 3 ? V{.16f, .18f, .17f} : (w.rig.type == 2 ? V{.43f, .13f, .045f} : V{.43f, .40f, .29f});
        add(g, FxKind::Shard, p + d * .14f, d * r.range(2.f, final ? 6.7f : 3.4f), tint, r.range(1.4f, 3.4f),
            r.range(.057f, final ? .27f : .11f), {}, scrap[i % 6]);
    }
    g.sound(final ? Sound::CoreBurst : Sound::JointPop, p, false);
}
} // namespace
void Game::impact(V p, V dir, SurfaceHit surface, int weapon, bool armor, bool audible) {
    V n = len(surface.normal) > .5f ? surface.normal : -dir;
    if(!armor && std::abs(n.y)<.1f){
        // Bulkheads have thin visible cladding in front of their collision hull.
        // Place the cosmetic contact on that facing sheet, not buried behind it.
        V probe=p+n*.88f;
        float best=.88f;
        for(const auto &skin:world.wallSkins){
            float t=rayBox(probe,-n,skin.lo,skin.hi,best);
            if(t>0 && t<best){best=t;surface.material=skin.material;}
        }
        p=probe-n*best;
    }
    bool dusty = !armor && surface.material == Concrete;
    p += n * .022f;
    auto &r = fxRandom;
    float power = weapon == 2 ? .67f : 1.f;
    int count = (weapon == 2 ? 3 : 7) + (int)cfg[Quality];
    if (dusty) {
        for (int i = 0; i < (weapon == 2 ? 2 : 5); ++i) {
            V d = unit(n * 1.3f + scatter(r));
            add(*this, FxKind::Dust, p + d * .035f, d * r.range(.55f, 2.1f), stone, r.range(.32f, .75f),
                power * r.range(.08f, .19f));
        }
    } else {
        V bounce = dir - n * (2 * dot(dir, n));
        jet(*this, p, unit(bounce + n * .42f), count, weapon == 0 ? 9 : 7);
        add(*this, FxKind::Dust, p, n * .55f, soot, .44f, .092f * power);
        if (audible)
            add(*this, FxKind::Flash, p, {}, weapon == 0 ? V{.49f, .77f, 1} : V{1, .61f, .27f}, .053f, .18f);
    }
    for (int i = 0; i < (dusty ? count / 2 : 1); ++i) {
        V d = unit(n * 1.3f + scatter(r));
        add(*this, FxKind::Shard, p, d * r.range(1.1f, 4.3f), dusty ? stone : V{.27f, .28f, .25f},
            r.range(.31f, .85f), power * r.range(.018f, .056f), {}, dusty ? Mesh::Casting : Mesh::Plate);
    }
    if (!armor && effects.size() < 600)
        add(*this, FxKind::Mark, p - n * .017f, {}, dusty ? V{.14f, .125f, .10f} : V{.079f, .071f, .058f}, 3.6f,
            r.range(.036f, .083f) * power, n);
    if (audible)
        sound(dusty ? Sound::StoneHit : Sound::Impact, p, false);
}
void Game::tracer(V from, V end, int weapon) {
    if (health > 0 && len(from - eye()) < .01f) {
        // Offset only the visible streak, never the original hit test.
        from += camera().apply({mix(.18f, 0, aim), mix(-.13f, -.06f, aim), .50f});
    }
    float span = len(end - from);
    if (span < 1.25f)
        return;
    V dir = (end - from) / span;
    add(*this, FxKind::Tracer, from, dir, weapon == 0 ? V{.46f, .78f, 1} : V{1, .72f, .39f},
        .022f + span / 700.f, span);
}
void Game::disableRig(const Enemy &e) {
    Wreck w{e};
    w.rig.flash = 0;
    w.rig.previousPosition = w.rig.b.p;
    w.rig.b.v = flat(e.b.v) * .19f + V{0, std::min(0.f, e.b.v.y), 0};
    w.lean = (e.id % 2) ? 1.f : -1.f;
    wrecks.push_back(w);
    jet(*this, wreckPoint(w, {.19f, 1.25f, .08f}), rotation(e.yaw).apply({.7f, .45f, .2f}), 13, 7);
}
void Game::tickEffects(float dt) {
    for (auto &w : wrecks) {
        w.rig.previousPosition = w.rig.b.p;
        w.rig.b.v.y -= 18 * dt;
        w.rig.b.v.x *= std::exp(-5 * dt);
        w.rig.b.v.z *= std::exp(-5 * dt);
        V old = w.rig.b.p;
        world.move(w.rig.b, dt);
        for (auto &f : w.rig.motion.feet) {
            f.p += w.rig.b.p - old;
            f.previous = f.p;
        }
        w.age += dt;
        if (w.age < ruptureAt && (w.vent -= dt) <= 0) {
            w.vent = .092f;
            V p = wreckPoint(w, {.22f, 1.25f, -.12f});
            jet(*this, p, wreckTilt(w).apply({.85f, .32f, -.2f}), 3, 5.4f);
            add(*this, FxKind::Dust, p, {.26f, .82f, -.12f}, soot, 1.15f, .115f);
        }
        constexpr float at[] = {.24f, .63f, ruptureAt};
        while (w.stage < 3 && w.age >= at[w.stage]) {
            ++w.stage;
            rupture(*this, w, w.stage == 3);
        }
    }
    std::erase_if(wrecks, [](const Wreck &w) { return w.stage == 3; });
    for (auto &e : effects) {
        e.age += dt;
        if (e.kind == FxKind::Mark || e.kind == FxKind::Tracer || e.kind == FxKind::Flash)
            continue;
        if (e.kind == FxKind::Dust || e.kind == FxKind::Flame) {
            // Drag on the initial puff; buoyancy outlasts the pressure impulse.
            e.v = e.v * std::exp(-1.8f * dt) + V{.11f, 1.05f, 0} * dt;
            e.p += e.v * dt;
            continue;
        }
        e.v.y -= (e.kind == FxKind::Mote ? 6.f : 11.f) * dt;
        V move = e.v * dt;
        if (e.kind == FxKind::Shard || e.kind == FxKind::Spark) {
            float extent = len(move);
            SurfaceHit hit;
            float t = world.ray(e.p, unit(move), extent, &hit);
            if (t < extent) {
                e.p += unit(move) * t + hit.normal * .007f;
                e.v = (e.v - hit.normal * (1.30f * dot(e.v, hit.normal))) * .61f;
                if (e.kind == FxKind::Spark)
                    e.age += .055f;
                continue;
            }
        }
        e.p += move;
    }
    std::erase_if(effects, [](const Fx &e) { return e.age >= e.life; });
}
} // namespace dc
