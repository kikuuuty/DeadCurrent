#include "game.hpp"

namespace dc {
namespace {
struct Gait {
    int count;
    float cycleLength, stance, clearance;
    std::array<float, 4> phase;
};
constexpr Gait gaits[] = {{2, 2.65f, .48f, .24f, {0, .5f}},
                          {3, 2.30f, .63f, .26f, {0, .333f, .667f}},
                          {4, 2.85f, .56f, .17f, {0, .52f, .45f, .97f}}};
V socket(int type, int j) {
    float side = j % 2 ? -1.f : 1.f;
    if (type == 2)
        return {side * .435f, .079f, j < 2 ? .265f : -.23f};
    if (type == 1)
        return j == 2 ? V{0, .067f, -.51f} : V{side * .434f, .067f, .27f};
    return {side * .266f, .067f, .085f};
}
V floorPoint(const World &w, V p, float sole) {
    V start = p + V{0, .48f, 0};
    float depth = w.ray(start, {0, -1, 0}, 1.4f);
    if (depth > .001f && depth < 1.4f)
        p.y = start.y - depth;
    p.y += sole;
    return p;
}
// Exact critically damped step for a constant goal, independent of render FPS.
template <class T> void spring(T &x, T &v, T goal, float rate, float dt) {
    T d = x - goal, impulse = v + d * rate;
    float k = std::exp(-rate * dt);
    x = goal + (d + impulse * dt) * k;
    v = (v - impulse * (rate * dt)) * k;
}
} // namespace
void animatePatrol(Enemy &e, const World &w, float dt) {
    auto &m = e.motion;
    const Gait &g = gaits[e.type];
    float scale = e.b.height / 1.95f;
    V velocity = flat(e.b.p - e.previousPosition) / dt;
    if (!m.initialized) {
        m.pose.pelvisYaw = m.pose.turretYaw = e.yaw;
        m.phase = std::fmod(e.id * .173f, 1.f);
        m.grounded = e.b.ground;
        for (int j = 0; j < g.count; ++j) {
            V s = socket(e.type, j) * scale;
            auto &f = m.feet[j];
            f.p = f.from = f.to = floorPoint(w, e.b.p + rotation(e.yaw).apply(flat(s)), s.y);
        }
        m.initialized = true;
    }
    m.previous = m.pose;
    float speed = len(velocity), run = sat(speed / 8);
    m.speed = lerp(m.speed, velocity, decay(9, dt));
    float targetYaw = e.yaw;
    if (speed > .3f) {
        float side = std::remainder(std::atan2(velocity.x, velocity.z) - e.yaw, 2 * pi);
        // Keep the firing arc even when backpedalling; swivel hips into lateral travel.
        targetYaw += std::sin(side) * (.57f * run);
    }
    m.pose.pelvisYaw = angleMix(m.pose.pelvisYaw, targetYaw, decay(e.type == 2 ? 8.f : 12.f, dt));
    float turn = std::abs(std::remainder(m.pose.pelvisYaw - m.previous.pelvisYaw, 2 * pi)) / dt;
    float cadence = (speed + turn * .50f) / (g.cycleLength * scale);
    // Finish an already airborne swing after a quick stop, then stand still.
    bool settling = false;
    for (int j = 0; j < g.count; ++j) {
        V home = e.b.p + rotation(m.pose.pelvisYaw).apply(flat(socket(e.type, j)) * scale);
        settling |= m.feet[j].swinging || len(flat(m.feet[j].p - home)) > .26f * scale;
    }
    m.phase = std::fmod(m.phase + dt * std::max(settling ? 1.7f : 0.f, cadence), 1.f);
    Frame basis = rotation(m.pose.pelvisYaw);
    float land = e.b.ground && !m.grounded ? sat(-m.vertical / 10) : 0;
    m.springSpeed -= land * (e.type == 2 ? 3.6f : 2.7f);
    spring(m.compression, m.springSpeed, 0.f, 12, dt);
    float sideLoad = 0, load = 0;
    for (int j = 0; j < g.count; ++j) {
        auto &f = m.feet[j];
        f.previous = f.p;
        V s = socket(e.type, j) * scale;
        V neutral = e.b.p + basis.apply(flat(s));
        float ph = std::fmod(m.phase + g.phase[j], 1.f);
        if (!e.b.ground) {
            float side = j % 2 ? -1.f : 1.f;
            V tuck = neutral + basis.apply(V{side * .045f, .18f + (.08f * side), -.12f * side} * scale);
            f.p = lerp(f.p, tuck, decay(21, dt));
            f.swinging = false;
        } else if (!m.grounded) {
            f.p = f.to = floorPoint(w, neutral, s.y);
            f.swinging = false;
        } else if (ph >= g.stance &&
                   (cadence > .055f || f.swinging || len(flat(f.p - neutral)) > .26f * scale)) {
            float u = (ph - g.stance) / (1 - g.stance);
            bool takeoff = !f.swinging;
            if (takeoff) {
                f.from = f.p;
                f.swinging = true;
            }
            if (u < .8f || takeoff) {
                float lead = (1 - ph + g.stance * .48f) / std::max(1.7f, cadence);
                V leadStep = velocity * lead;
                float lim = g.cycleLength * scale * .75f;
                if (len(leadStep) > lim)
                    leadStep = unit(leadStep) * lim;
                f.to = floorPoint(w, neutral + leadStep, s.y);
            }
            f.p = lerp(f.from, f.to, eased(u));
            f.p.y += std::sin(pi * u) * g.clearance * scale * (.38f + .62f * run);
        } else {
            if (f.swinging) {
                f.p = f.to;
                f.swinging = false;
            }
            float support = std::sin(pi * sat(ph / g.stance));
            sideLoad += dot(f.p - e.b.p, basis.r) * support;
            load += support;
        }
    }
    float lateral = dot(m.speed, basis.r), advance = dot(m.speed, basis.f);
    float dash = sat(e.mind.dash / .16f);
    m.pose.weight =
        mix(m.pose.weight, clamp(sideLoad / std::max(.5f, load), -.36f, .36f) * .21f * run, decay(18, dt));
    m.pose.roll = mix(m.pose.roll, clamp(-lateral * (.014f + .009f * dash) - m.pose.weight * .58f, -.33f, .33f),
                      decay(13, dt));
    m.pose.pitch = mix(m.pose.pitch, clamp(-advance * .012f, -.19f, .14f), decay(11, dt));
    m.pose.lift = m.compression - .066f * dash - .045f * run + .033f * run * std::cos(m.phase * 4 * pi);
    m.pose.turretYaw = angleMix(m.pose.turretYaw, e.yaw, decay(24, dt));
    m.pose.turretPitch = mix(m.pose.turretPitch, clamp(e.mind.pitch, -.55f, .55f), decay(21, dt));
    m.grounded = e.b.ground;
    m.vertical = e.b.v.y;
}

void animatePlayer(Game &g, const Input &in, float dt) {
    auto &m = g.carry;
    m.previous = m.pose;
    m.previousBlow = m.blow;
    spring(m.blow, m.blowRate, V{}, g.gun == 2 ? 13.f : g.gun == 1 ? 23.f : 17.f, dt);
    Frame f = rotation(g.yaw);
    V v = flat(g.player.p - g.previousPosition) / dt;
    float speed = len(v), walk = sat(speed / g.cfg[Speed]);
    float loose = 1 - eased(g.aim), shake = g.cfg[Shake];
    float side = clamp(dot(v, f.r) / g.cfg[Speed], -1.6f, 1.6f);
    float front = clamp(dot(v, f.f) / g.cfg[Speed], -1.6f, 1.6f);
    bool running = in.sprint && front > .45f && g.player.ground && !in.fire && !g.reload;
    m.sprint = mix(m.sprint, running ? walk : 0.f, decay(running ? 7.f : 15.f, dt));
    if (g.player.ground)
        m.stepPhase += speed * dt * pi / 2.45f;
    if (!m.grounded && g.player.ground)
        m.settleRate -= std::min(3.6f, std::max(0.f, -m.vertical) * .38f);
    spring(m.settle, m.settleRate, 0.f, 13, dt);
    float beat = m.stepPhase, stride = g.player.ground ? walk : 0;
    float turn = clamp(in.turn / dt, -6.f, 6.f), tilt = clamp(in.tilt / dt, -5.f, 5.f);
    float air = clamp(g.player.v.y / 9, -1.f, 1.f);
    float run = m.sprint, dash = sat(g.dash / .12f);
    // The sight settles onto the reticle as ADS blends in. Impacts and inertia
    // live on the arm rig, never on the aiming ray or collision capsule.
    V offset{-.035f * side - .006f * turn + .026f * run, -.066f * run - .020f * air - .023f * dash,
             -.058f * run - .026f * front};
    offset += V{.013f * std::sin(beat) * stride, .012f * std::cos(2 * beat) * stride + m.settle, 0} * shake;
    V angles{-.28f * run - .012f * turn, -.29f * run - .014f * tilt + .065f * air + m.settle * .7f * shake,
             -.24f * run - .082f * side - .12f * side * dash - .010f * turn};
    spring(m.pose.offset, m.offsetRate, offset * loose, 21, dt);
    spring(m.pose.angles, m.angleRate, angles * loose, 19, dt);
    m.vertical = g.player.v.y;
    m.grounded = g.player.ground;
}
} // namespace dc
