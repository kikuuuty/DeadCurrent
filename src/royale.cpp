#include "game.hpp"
#include "brain.hpp"
namespace dc {
const Enemy *Game::rival(int id) const {
    for (auto &e : enemies)
        if (e.id == id && e.hp > 0)
            return &e;
    return nullptr;
}
const Body *Game::body(int id) const {
    if (id == 0)
        return health > 0 ? &player : nullptr;
    auto *e = rival(id);
    return e ? &e->b : nullptr;
}
V Game::spectatorEye() const {
    if (auto *e = rival(watch)) {
        V p = e->b.p + V{0, e->b.height * .82f, 0}, d = unit(-forward(e->yaw) + V{0, .40f, 0});
        return p + d * std::max(0.f, world.ray(p, d, 3.85f) - .16f);
    }
    return eye();
}
void Game::startRoyale() {
    waveBanner = 2.6f;
    sound(Sound::Wave);
    // Separated starts: both galleries, opposite lock and lower yard. Rotate the
    // competitors, not just their personalities, between rematches.
    std::array<V, entrants> pads = {world.starts[0], world.starts[1], world.starts[2], world.starts[6],
                                    world.starts[5]};
    for (int j = entrants - 1; j > 0; --j)
        std::swap(pads[j], pads[rng.next() % (j + 1)]);
    previousPosition = player.p = pads.back();
    yaw = std::atan2(-player.p.x, -player.p.z);
    for (int j = 0; j < 4; j++) {
        Enemy e;
        e.duelist = true;
        e.id = ++uid;
        e.type = j == 3 ? 0 : j;
        e.b.p = e.previousPosition = pads[j];
        e.b.radius = e.type == 2 ? .53f : .39f;
        e.b.height = e.type == 2 ? 2.26f : 1.90f;
        e.hp = e.maxHP = e.type == 2 ? 126.f : 100.f;
        e.mind.armor = e.type == 2 ? 45.f : 35.f;
        e.mind.weapon = e.type == 0 ? 2 : e.type == 1 ? 0 : 1;
        e.mind.hand = rng.f() < .5f ? -1 : 1;
        e.mind.lastFoot = e.b.p;
        e.mind.random.state=rng.next()|1u;
        e.yaw = std::atan2(-e.b.p.x, -e.b.p.z);
        e.think = .06f * j;
        e.cool = .7f;
        e.mind.dashWait = .4f;
        e.mind.aimPoint = e.b.p + forward(e.yaw) * 10 + V{0, 1.4f, 0};
        enemies.push_back(e);
    }
}
void Game::fireRayOrBolt(int by, V p, V d, int weapon, bool tracer) {
    if (weapon == 0) {
        bolts.push_back({p, unit(d) * 37.f, by, 2.1f,++boltSerial});
        return;
    }
    traceShot(by, p, d, weapon, tracer);
}
float Game::traceShot(int by, V p, V d, int weapon, bool tracer, float limit) {
    SurfaceHit surface;
    float dist = world.ray(p, d, limit,&surface);
    int victim = -1;
    bool head = false;
    for (int id = 0; id < entrants; id++) {
        if (id == by)
            continue;
        const Body *b = body(id);
        if (!b)
            continue;
        for (int h = 0; h < 4; h++) {
            float rr = b->radius * (h == 3 ? .82f : 1.13f);
            V center=b->p+V{0,b->height*(.23f+h*.20f),0};
            float t = raySphere(p, d, center, rr, dist);
            if (t < dist) {
                dist = t;
                victim = id;
                surface={unit(p+d*t-center),Steel};
                head = h == 3;
            }
        }
    }
    V end = p + d * dist;
    if (victim >= 0) {
        float fall = weapon == 2 ? clamp(1.25f - dist / 39, .27f, 1.f) : 1.f;
        deal(by, victim, guns[weapon].damage * fall * (head ? 1.55f : 1), p);
        if (by == 0)
            hit = .17f;
        if (by > 0 && victim > 0)
            ++stats.botHitsBot;
        if(victim!=0)impact(end,d,surface,weapon,true,tracer||weapon==0);
    } else if (dist < limit)
        impact(end,d,surface,weapon,false,tracer||weapon==0);
    if(tracer) this->tracer(p,end,weapon);
    return dist;
}
void Game::deal(int by, int victim, float amount, V from) {
    if (mode != Mode::Playing || remaining < 2 || !body(victim) || victim == by)
        return;
    auto apply = [&](float &hp, float &plate) {
        float absorb = by == yard ? 0.f : std::min(plate, amount * .70f);
        plate -= absorb;
        hp = std::max(0.f, hp - amount + absorb);
    };
    if (victim == 0) {
        apply(health, armor);
        hurt = .60f;
        V d = from - player.p;
        damageAngle = std::atan2(d.x, d.z) - yaw;
        sound(Sound::Hurt);
        if (health <= 0)
            eliminated(by, victim);
        return;
    }
    for (auto &e : enemies)
        if (e.id == victim) {
            apply(e.hp, e.mind.armor);
            e.alert = 1.4f;
            e.mind.pressure = 1.6f;
            if(by>=0)rememberHit(e,from,gameTime);
            if (e.hp <= 0) {
                eliminated(by, victim);
                disableRig(e);
            }
            return;
        }
}
void Game::eliminated(int by, int victim) {
    table[victim].place = remaining--;
    table[victim].killer = by;
    if (by >= 0) {
        ++table[by].frags;
        if (by == 0)
            ++kills;
        else if (victim > 0)
            ++stats.botFrags;
    }
    feed.push_back({by, victim, gameTime});
    sound(Sound::Kill);
    if (remaining == 1) {
        int last = -1;
        for (int id = 0; id < entrants; id++)
            if (body(id)) {
                last = id;
                break;
            }
        table[last].place = 1;
        winner = last;
        mode = winner == 0 ? Mode::Won : Mode::Lost;
        sound(Sound::Wave);
    }
    if (victim == 0) {
        watch = by;
        dash = aim = reload = flash = 0;
    }
}
void Game::royaleTick(float dt, const Input &in) {
    for (auto &b : bolts) {
        float distance = len(b.v) * dt;
        V d = unit(b.v);
        float travelled = traceShot(b.by, b.p, d, 0, false, distance);
        b.p += d * travelled;
        b.life -= dt;
        if (travelled < distance) {
            b.life = 0;
        }
    }
    std::erase_if(bolts, [](const Bolt &b) { return b.life <= 0; });
    size_t n = enemies.size();
    ++duelFrame;
    for (size_t k = 0; k < n && remaining > 1; k++) {
        auto &e = enemies[(duelFrame + k) % n];
        if (e.hp > 0)
            duelAI(e, dt);
    }
    // The last phase drains the entire yard so two hidden survivors cannot tie
    // the match up indefinitely. The same field and ticks apply to every entrant.
    if (gameTime >= closeAt && (zoneTick -= dt) <= 0) {
        zoneTick = .5f;
        // If several would be eliminated on the same field tick, resolve the
        // furthest from the safe centre first, not the player or the lowest id.
        std::array<std::pair<float, int>, entrants> radial{};
        for (int id = 0; id < entrants; id++) {
            auto b = body(id);
            radial[id] = {b ? len(flat(b->p)) : -100.f, id};
        }
        std::sort(radial.rbegin(), radial.rend());
        for (auto [d, id] : radial)
            if (remaining > 1 && d >= 0 && (d > radius() || gameTime > 105))
                deal(yard, id, gameTime > 85 ? 12.f : 5.f, {});
    }
    if (health <= 0 && (!rival(watch) || in.cycle || in.press)) {
        int step = in.cycle < 0 ? -1 : 1;
        for (int i = 0; i < entrants; i++) {
            watch = (watch + entrants + step) % entrants;
            if (rival(watch))
                break;
        }
    }
}
} // namespace dc
