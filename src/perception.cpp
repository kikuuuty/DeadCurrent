#include "brain.hpp"
namespace dc {
namespace {
V eyeOf(const Enemy &e) {
    return e.b.p + V{0, e.b.height * .77f, 0};
}
bool exposed(const Game &g, const Enemy &e, V p, int subject = -1) {
    V origin = eyeOf(e), v = p - origin;
    Frame f = rotation(e.yaw, e.mind.pitch);
    float z = dot(v, f.f);
    float ty = std::tan(g.cfg[Fov] * pi / 360), tx = ty * g.viewAspect;
    if (z <= .07f || std::abs(dot(v, f.u)) > z * ty || std::abs(dot(v, f.r)) > z * tx ||
        !g.world.visualLine(origin, p))
        return false;
    // Body silhouettes also occlude a contact: conservative capsule bounds.
    float distance = len(v);
    V dir = unit(v);
    auto blocks = [&](const Body &b) {
        V lo = b.p - V{b.radius, 0, b.radius}, hi = b.p + V{b.radius, b.height, b.radius};
        return rayBox(origin, dir, lo, hi, distance) < distance - .05f;
    };
    if (subject != 0 && g.health > 0 && blocks(g.player))
        return false;
    for (auto &o : g.enemies)
        if (o.id != e.id && o.id != subject && o.hp > 0 && blocks(o.b))
            return false;
    return true;
}
float quant(float x, float n) {
    return std::round(x / n) * n;
}
} // namespace
Acoustic acoustics(const World &w, V p, V ear, V right, Sound s) {
    V d = p - ear;
    float distance = len(d);
    float power = s == Sound::Step ? .42f : s == Sound::Reload ? .55f : s == Sound::Supply ? .72f : 1;
    float gain = power / (1 + .095f * distance);
    if (!w.sight(ear, p))
        gain *= .20f;
    return {gain >= .115f ? gain : 0.f, dot(unit(d), right)};
}
void Game::emit(Sound s, V p, int source, bool local) {
    sound(s, p, local);
    for (auto &e : enemies)
        if (e.hp > 0 && e.id != source) {
            Frame f = rotation(e.yaw);
            auto a = acoustics(world, p, eyeOf(e), f.r, s);
            if (!a.gain)
                continue;
            if (s == Sound::Rifle || s == Sound::Pistol || s == Sound::Scatter || s == Sound::Enemy)
                e.mind.heardShot = gameTime;
            // The stereo mix conveys left/right and loudness, not ID, elevation or
            // front/back. Store an ambiguous azimuth hypothesis at the listener's height.
            float lateral = clamp(quant(a.pan, .34f), -1.f, 1.f);
            e.mind.heard = {unit(f.r * lateral + f.f * std::sqrt(std::max(0.f, 1 - lateral * lateral))),
                            gameTime, a.gain > .32f};
        }
}
void rememberHit(Enemy &e, V from, float now) {
    V d = from - e.b.p;
    if (len(flat(d)) < .01f)
        return;
    e.mind.hitBearing = {forward(quant(std::atan2(d.x, d.z), pi / 8)), now, true};
    e.mind.pressure = 1.6f;
}
void sampleScene(const Game &g, Enemy &e) {
    auto &m = e.mind;
    float t = g.gameTime;
    for (auto &c : m.memory)
        c.visible = false;
    auto observe = [&](int id, const Body &b) {
        V point = b.p + V{0, b.height * .71f, 0};
        if (!exposed(g, e, point, id))
            return;
        auto &c = m.memory[id];
        float age = t - c.seenAt;
        V p{quant(b.p.x, .10f), quant(b.p.y, .10f), quant(b.p.z, .10f)};
        if (age > .65f || c.seenAt < 0) {
            c.acquired = t;
            c.velocity = {};
        } else if (age > .01f) {
            V measured = (p - c.pos) / age;
            float speed = len(measured);
            if (speed > 18)
                measured = unit(measured) * 18;
            c.velocity = lerp(c.velocity, measured, .58f);
        }
        c.pos = p;
        c.aimHeight = quant(b.height * .71f, .10f);
        c.seenAt = c.at = t;
        c.visible = true;
    };
    if (g.health > 0)
        observe(0, g.player);
    if (g.rules == Rules::Royale) {
        for (const auto &o : g.enemies)
            if (o.id != e.id && o.hp > 0)
                observe(o.id, o.b);
        for (const auto &frag : g.feed)
            m.memory[frag.victim] = {}; // public HUD
    }
    for (size_t i = 0; i < g.items.size(); i++) {
        auto &pad = m.pads[i];
        const auto &item = g.items[i];
        bool visible = exposed(g, e, item.p + V{0, .71f, 0});
        if (visible) {
            bool present = item.timer <= 0;
            // Only a witnessed transition timestamps collection. Merely arriving
            // at an empty pad cannot reveal the remaining cooldown.
            if (!present && pad.inView && pad.state == PadMemory::Present)
                pad.due = t + (item.armor ? 17.f : 11.f);
            if (present)
                pad.due = -1;
            if (!present && pad.state != PadMemory::Empty && pad.due < 0)
                pad.avoidUntil = t + 4.5f;
            pad.state = present ? PadMemory::Present : PadMemory::Empty;
            pad.observed = t;
        }
        pad.inView = visible;
    }
    // Velocity of a projectile is inferred from two visible samples, not read
    // from its physics state. No omnidirectional instant warning.
    unsigned found = 0;
    for (auto &b : g.bolts)
        if (b.by != e.id && exposed(g, e, b.p)) {
            if (found && b.serial != m.traceSerial)
                continue;
            found = b.serial;
            if (b.serial == m.traceSerial)
                break;
        }
    if (found)
        for (auto &b : g.bolts)
            if (b.serial == found) {
                if (found == m.traceSerial && t - m.traceSeen > .01f && t - m.traceSeen < .5f) {
                    V v = (b.p - m.tracePos) / (t - m.traceSeen) - e.b.v, dp = eyeOf(e) - b.p;
                    float eta = dot(dp, v) / std::max(1.f, dot(v, v));
                    if (eta > .08f && eta < .65f && len(dp - v * eta) < 1.35f) {
                        m.threatUntil = t + .17f;
                        m.evadeDir = unit(cross(v, {0, 1, 0}));
                    }
                }
                m.tracePos = b.p;
                m.traceSeen = t;
                break;
            }
    m.traceSerial = found;
    for (auto &c : m.memory)
        if (!c.visible && c.seenAt >= 0 && t - c.at < 5.2f && exposed(g, e, c.pos + V{0, c.aimHeight, 0}))
            c.at = -100; // searched an empty last-known position
}
} // namespace dc
