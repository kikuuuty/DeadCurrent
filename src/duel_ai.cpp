#include "brain.hpp"
#include <queue>

namespace dc {
namespace {
float dist(V a, V b) {
    return len(flat(a - b));
}
float excess(const ArenaView &a, V p) {
    return std::max(0.f, len(flat(p)) - a.radius + 1.5f);
}
float preferred(const Enemy &e) {
    return e.mind.weapon == 2 ? 7.f : e.type == 1 ? 22.f : e.type == 2 ? 14.f : 12.f;
}
constexpr int goals = (int)Intent::Count;
enum Fact : unsigned {
    Known = 1,
    Sight = 2,
    Range = 4,
    Ready = 8,
    Safe = 16,
    Pad = 32,
    Gear = 64,
    Strike = 128,
    Core = 256
};
struct Rule {
    Move op;
    unsigned pre, set, clear;
    float cost;
};
struct Belief {
    unsigned facts = 0;
    int pad = -1;
    float supply = -100, pressure = 0;
};
float travelTime(V from, V to) {
    return .35f + dist(from, to) / 7.f + std::abs(from.y - to.y) * .55f;
}
bool usefulPad(const Enemy &e, int i, bool royale) {
    bool armor = i == 0 || i == 3;
    return !royale ? e.hp < e.maxHP * .65f
           : armor ? e.mind.armor < 94
                   : e.mind.ammo[e.mind.weapon] < guns[e.mind.weapon].cap * 3;
}
float padScore(const ArenaView &a, const Enemy &e, int i) {
    const auto &m = e.mind;
    const auto &pad = m.pads[i];
    V p = a.map.supplies[i];
    if (pad.avoidUntil > a.now || excess(a, p) > 1 || !usefulPad(e, i, a.royale))
        return -100;
    float eta = travelTime(e.b.p, p), wait = std::max(0.f, pad.due - a.now - eta);
    if (wait > 2.4f || (pad.inView && pad.state == PadMemory::Empty && pad.due < 0))
        return -100;
    float need = !a.royale            ? 1 - e.hp / e.maxHP
                 : (i == 0 || i == 3) ? 1 - m.armor / 100.f
                                      : 1 - sat(m.ammo[m.weapon] / float(guns[m.weapon].cap * 3));
    float confidence = pad.due >= 0                      ? .92f
                       : pad.state == PadMemory::Present ? mix(.93f, .55f, sat((a.now - pad.observed) / 8))
                                                         : .53f;
    float risk = 0;
    for (auto &c : m.memory)
        if (a.now - c.at < 4 && a.map.sight(p + V{0, 1.3f, 0}, c.pos + V{0, c.aimHeight, 0}))
            risk += .058f;
    return .21f + need * .86f + confidence * .23f - eta * .074f - wait * .16f - risk;
}
Belief interpret(const ArenaView &a, Enemy &e) {
    auto &m = e.mind;
    Belief b;
    int pick = -1;
    float best = -100;
    m.exposed = 0;
    for (int id = 0; id < entrants; id++) {
        const auto &c = m.memory[id];
        float age = a.now - c.at;
        if (age > 5.2f)
            continue;
        if (c.visible)
            ++m.exposed;
        float score = (c.visible ? 3.8f : 1.f) + 28.f / (4 + dist(e.b.p, c.pos)) - .43f * age +
                      (id == m.target ? .86f : 0);
        if (score > best) {
            best = score;
            pick = id;
        }
    }
    if (pick != m.target) {
        m.reaction = a.skill.reaction;
        m.burst = 0;
    }
    m.target = pick;
    bool visible = pick >= 0 && m.memory[pick].visible;
    if (pick >= 0)
        e.last = m.memory[pick].pos;
    float d = pick < 0 ? 17 : dist(e.b.p, e.last);
    if (a.royale && m.weaponLock <= 0 && m.reload <= 0 && pick >= 0) {
        int choice = m.weapon;
        float high = -1000;
        for (int k = 0; k < 3; k++) {
            if (m.mags[k] + m.ammo[k] <= 0)
                continue;
            float score = k == 0   ? 2 + sat((d - 16) / 12) * 3.1f
                          : k == 1 ? 4.4f - std::abs(d - 16) * .054f
                                   : 6.3f - d * .29f;
            score += (k == m.weapon ? .55f : 0) + (k == 0 && e.type == 1 ? .75f : 0) - (m.mags[k] ? 0 : 2.6f);
            if (score > high) {
                choice = k;
                high = score;
            }
        }
        if (choice != m.weapon) {
            m.weapon = choice;
            m.weaponLock = 1.1f;
            m.trigger = .29f;
            m.planned = false;
        }
    }
    for (int i = 0; i < (int)a.map.supplies.size(); i++) {
        float value = padScore(a, e, i) + (m.intent == Intent::Recover && i == m.goalPad ? .16f : 0);
        if (value > b.supply) {
            b.pad = i;
            b.supply = value;
        }
    }
    bool ready = a.royale ? m.mags[m.weapon] > 0 : e.rounds > 0;
    bool spaced = d > preferred(e) * .31f && d < (m.weapon == 2 ? 14.f : e.type == 1 ? 40.f : 29.f);
    b.facts = (pick >= 0 ? Known : 0) | (visible ? Sight : 0) | (m.exposed == 0 ? Safe : 0) |
              (spaced ? Range : 0) | (ready ? Ready : 0) | (m.collected ? Gear : 0) |
              (excess(a, e.b.p) < .35f ? Core : 0);
    if (m.goalPad >= 0 && len(a.map.supplies[m.goalPad] - e.b.p) < 1.32f)
        b.facts |= Pad;
    b.pressure = sat(m.pressure * .58f + (m.exposed > 1 ? .40f : 0));
    return b;
}
unsigned goalFact(Intent g) {
    constexpr unsigned end[] = {Known, Strike, Gear, Ready, Safe, Core};
    return end[(int)g];
}
Routine plan(const Enemy &e, const Belief &b) {
    const auto &m = e.mind;
    unsigned start = b.facts, goal = goalFact(m.intent);
    if (m.intent == Intent::Recover && m.exitAfterPickup)
        goal |= Safe;
    if (m.intent == Intent::Refit)
        start &= ~Ready; // topping off a partial magazine
    float danger = b.pressure + (m.exposed ? .25f : 0);
    Rule edges[] = {{Move::Sweep, 0, Known, 0, 2},
                    {Move::Flank, Known, Sight | Range, Safe, 2.75f - danger},
                    {Move::Close, Known, Sight | Range, Safe, 2.2f + (e.type == 1 ? .75f : 0)},
                    {Move::Orbit, Sight, Range, 0, 1.05f},
                    {Move::Break, Known, Safe, Sight, 1.08f},
                    {Move::Reload, 0, Ready, 0, 1.3f},
                    {Move::Travel, 0, Pad, m.exitAfterPickup ? Safe : 0u, 1.7f},
                    {Move::Pickup, Pad, Gear, 0, .2f},
                    {Move::Volley, Sight | Range | Ready, Strike, 0, .5f},
                    {Move::Inward, 0, Core, 0, 1}};
    struct Node {
        float cost;
        unsigned state;
        bool operator<(const Node &o) const { return cost > o.cost; }
    };
    std::array<float, 512> cost;
    cost.fill(1e6f);
    std::array<int, 512> parent{}, via{};
    std::priority_queue<Node> open;
    open.push({0, start});
    cost[start] = 0;
    while (!open.empty()) {
        auto n = open.top();
        open.pop();
        if (n.cost > cost[n.state])
            continue;
        if ((n.state & goal) == goal) {
            Routine r;
            for (auto s = n.state; s != start; s = parent[s])
                r.steps[r.length++] = edges[via[s]].op;
            std::reverse(r.steps.begin(), r.steps.begin() + r.length);
            return r;
        }
        for (int i = 0; i < (int)std::size(edges); i++) {
            auto edge = edges[i];
            if ((n.state & edge.pre) != edge.pre)
                continue;
            if (edge.op == Move::Reload && e.duelist && !m.ammo[m.weapon])
                continue;
            float penalty =
                !(n.state & Safe) && (edge.op == Move::Reload || edge.op == Move::Travel) ? danger * 3.4f : 0;
            unsigned next = (n.state | edge.set) & ~edge.clear;
            float v = n.cost + edge.cost + penalty;
            if (v < cost[next]) {
                cost[next] = v;
                parent[next] = n.state;
                via[next] = i;
                open.push({v, next});
            }
        }
    }
    return {};
}
void strategy(const ArenaView &a, Enemy &e, Belief b) {
    auto &m = e.mind;
    bool ready = b.facts & Ready, seen = b.facts & Sight, known = b.facts & Known;
    float mag = a.royale ? m.mags[m.weapon] / float(guns[m.weapon].cap) : e.rounds / float(e.type == 2 ? 8 : 5);
    float preempt = excess(a, e.b.p) + (a.royale && a.now > Game::closeAt ? 1.8f : 0);
    std::array<float, goals> utility{
        known ? -.8f : .50f,
        known ? (.68f + (seen ? .16f : 0) - .31f * b.pressure) : -2.f,
        b.supply,
        mag < .75f && (!a.royale || m.ammo[m.weapon] > 0)
            ? (ready ? .27f + (1 - mag) * .49f + (seen ? -.23f : .13f) : 1.65f)
            : -2.f,
        seen ? .12f + .88f * b.pressure + .37f * (1 - e.hp / e.maxHP) : -2.f,
        a.royale && !(b.facts & Core) && a.now > Game::closeAt ? 1.45f + preempt * .13f : -2.f};
    if (!known && a.now - m.heardShot < 1.8f)
        utility[(int)Intent::Hunt] +=
            .22f * sat(m.armor / 65.f); // investigate when equipped, resupply when vulnerable
    bool success = m.intent == Intent::Fight   ? m.fired
                   : m.intent == Intent::Refit ? m.reload == 0 && mag >= .98f
                                               : (b.facts & goalFact(m.intent)) != 0;
    if (m.intent == Intent::Recover && m.collected) {
        success = !m.exitAfterPickup || m.exposed == 0;
        if (success)
            ++m.recoveries;
        else
            utility[(int)Intent::Recover] = 1.38f;
    }
    bool expired = a.now - m.since > (m.intent == Intent::Recover ? 9.f
                                      : m.intent == Intent::Hunt  ? 5.f
                                                                  : 4.5f);
    bool invalid =
        (m.intent == Intent::Recover && !m.collected && (m.goalPad < 0 || padScore(a, e, m.goalPad) < -10)) ||
        (m.intent == Intent::Fight && m.goalTarget != m.target);
    if (expired || invalid) {
        if (expired && m.intent == Intent::Recover && m.goalPad >= 0)
            m.pads[m.goalPad].avoidUntil = a.now + 3;
        m.retryAfter[(int)m.intent] = a.now + (invalid ? .25f : .8f);
    }
    for (int j = 0; j < goals; j++)
        if (m.retryAfter[j] > a.now)
            utility[j] -= .55f;
    if (!success && !expired && !invalid)
        utility[(int)m.intent] += (a.now - m.since < 1.5f ? .49f : .23f);
    if (m.reload > 0)
        utility[(int)Intent::Refit] += 1;
    Intent goal = (Intent)std::distance(utility.begin(), std::max_element(utility.begin(), utility.end()));
    if (goal != m.intent || success || expired || invalid || m.since < 0) {
        if (m.intent != goal)
            ++m.goalsChanged;
        m.intent = goal;
        m.since = a.now;
        m.goalPad = goal == Intent::Recover ? b.pad : -1;
        m.goalTarget = m.target;
        m.exitAfterPickup = goal == Intent::Recover && known && m.exposed > 0;
        if (goal == Intent::Recover)
            ++m.supplyTrips;
        m.planned = false;
        m.fired = m.collected = false;
        b.facts &= ~(Gear | Pad);
        if (m.goalPad >= 0 && len(a.map.supplies[m.goalPad] - e.b.p) < 1.32f)
            b.facts |= Pad;
    }
    if (m.planned) {
        unsigned effect = 0;
        switch (m.move) {
        case Move::Travel:
            effect = Pad;
            break;
        case Move::Flank:
        case Move::Close:
            effect = Sight | Range;
            break;
        case Move::Break:
            effect = Safe;
            break;
        case Move::Orbit:
            effect = Range;
            break;
        case Move::Reload:
            if (!m.reload && mag > .0f)
                effect = Ready;
            break;
        case Move::Sweep:
            effect = Known;
            break;
        case Move::Pickup:
            effect = Gear;
            break;
        default:
            break;
        }
        if (effect && (b.facts & effect) == effect)
            ++m.routine.index;
        if (m.routine.index >= m.routine.length || a.now - m.actionStart > 3.7f)
            m.planned = false;
        else if (m.routine.steps[m.routine.index] == Move::Volley && (!seen || !ready || !(b.facts & Range)))
            m.planned = false;
        else if (m.routine.steps[m.routine.index] == Move::Pickup && !(b.facts & Pad))
            m.planned = false;
    }
    if (!m.planned) {
        m.routine = plan(e, b);
        ++m.replans;
        m.actionStart = a.now;
        e.routeTime = 0;
        if (m.routine.length == 0) {
            m.retryAfter[(int)m.intent] = a.now + .9f;
            m.move = Move::Sweep;
            return;
        }
        m.planned = true;
    }
    Move op = m.routine.steps[m.routine.index];
    if (op != m.move) {
        m.move = op;
        m.actionStart = a.now;
        e.routeTime = 0;
    }
}
V waypoint(const ArenaView &a, Enemy &e) {
    auto &m = e.mind;
    V p = e.b.p;
    if (m.move == Move::Inward)
        return a.map.point(a.map.node(unit(flat(p)) * std::max(0.f, a.radius - 5)));
    if ((m.move == Move::Travel || m.move == Move::Pickup) && m.goalPad >= 0)
        return a.map.supplies[m.goalPad];
    if (m.move == Move::Sweep) {
        Cue cue = m.hitBearing.at > m.heard.at ? m.hitBearing : m.heard;
        if (a.now - cue.at < 2.4f)
            return a.map.point(a.map.node(p + cue.bearing * (cue.strong ? 7.f : 12.f)));
        if (e.route.size() && dist(p, e.dest) > 1.2f && m.nextSweep > a.now)
            return e.dest;
        m.nextSweep = a.now + 4.4f;
        return a.map.starts[m.random.next() % a.map.starts.size()];
    }
    if (m.target < 0)
        return p;
    V tgt = e.last;
    float best = -1e8f;
    V pick = tgt;
    if (m.move == Move::Reload && m.exposed == 0)
        return p;
    for (V q : a.map.cover) {
        float walk = len(q - p), range = dist(q, tgt);
        if (walk < 1.6f || walk > 22)
            continue;
        bool sees = a.map.sight(q + V{0, 1.4f, 0}, tgt + V{0, 1.35f, 0});
        float s = -walk * .24f - .30f * std::abs(range - preferred(e)) - excess(a, q) * 3;
        if (m.move == Move::Break || m.move == Move::Reload)
            s += sees ? -16 : 8;
        else {
            s += sees ? 7 : -5;
            if (m.move == Move::Close)
                s -= range * .35f;
            if (m.move == Move::Flank)
                s += 6 * (1 - dot(unit(flat(p - tgt)), unit(flat(q - tgt))));
            if (e.type == 1)
                s += std::min(3.f, q.y) * .7f;
        }
        for (int j = 0; j < entrants; j++)
            if (j != m.target && a.now - m.memory[j].at < 2 &&
                a.map.sight(q + V{0, 1.4f, 0}, m.memory[j].pos + V{0, 1.3f, 0}))
                s -= 3;
        if (s > best) {
            best = s;
            pick = q;
        }
    }
    return pick;
}
void route(const ArenaView &a, Enemy &e) {
    V dest = waypoint(a, e);
    auto &m = e.mind;
    if (m.move == Move::Travel || m.move == Move::Break || m.move == Move::Inward || m.avoidNodeUntil > a.now) {
        std::array<float, World::nx * World::nz> risk{};
        // Sample exposure in 4m neighbourhoods. Only remembered threats are used;
        // stale sightings decay by predicted traversal time.
        for (int z = 0; z < World::nz; z += 4)
            for (int x = 0; x < World::nx; x += 4) {
                int i = z * World::nx + x;
                V p = a.map.point(i);
                p.y = std::max(0.f, p.y) + 1.4f;
                float eta = dist(e.b.p, p) / 8, r = 0;
                for (auto &c : m.memory) {
                    float conf = sat(1 - (a.now - c.at + eta * .45f) / 5.2f);
                    if (conf && a.map.sight(p, c.pos + V{0, c.aimHeight, 0}))
                        r += conf * (m.move == Move::Break ? 2.7f : 1.65f);
                }
                for (int dz = z; dz < std::min(z + 4, World::nz); dz++)
                    for (int dx = x; dx < std::min(x + 4, World::nx); dx++)
                        risk[dz * World::nx + dx] = r;
            }
        if (m.avoidNodeUntil > a.now)
            risk[a.map.node(m.avoidNode)] += 19;
        e.route = a.map.path(e.b.p, dest, &risk);
    } else
        e.route = a.map.path(e.b.p, dest);
    e.waypoint = 0;
    e.dest = dest;
    e.routeTime = m.random.range(.85f, 1.5f);
}
bool clear(const World &w, const Body &b, V dir, float d) {
    V offset{dir.z * b.radius, 0, -dir.x * b.radius}, p = b.p + V{0, .5f, 0};
    return w.ray(p + offset, dir, d) >= d && w.ray(p - offset, dir, d) >= d;
}
} // namespace
Motor thinkAndSteer(const ArenaView &a, Enemy &e, float dt, bool sampled) {
    auto &m = e.mind;
    Motor out;
    auto down = [&](float &t) { t = std::max(0.f, t - dt); };
    down(m.trigger);
    down(m.pressure);
    down(m.reaction);
    down(m.weaponLock);
    down(m.dash);
    down(m.dashWait);
    down(e.cool);
    down(e.flash);
    down(e.alert);
    e.routeTime -= dt;
    if (sampled)
        strategy(a, e, interpret(a, e));
    bool known = m.target >= 0, visible = known && m.memory[m.target].visible;
    V p = e.b.p, origin = p + V{0, e.b.height * .77f, 0}, toward = unit(flat(e.last - p)),
      side{toward.z, 0, -toward.x};
    float d = dist(p, e.last);
    if (m.move == Move::Volley || m.move == Move::Orbit) {
        if (e.routeTime <= 0) {
            if (!clear(a.map, e.b, side * (float)m.hand, 2.1f) || m.random.f() < .55f)
                m.hand = -m.hand;
            e.routeTime = m.random.range(.55f, 1.35f);
        }
        out.walk = unit(side * (float)m.hand + toward * clamp((d - preferred(e)) * .15f, -1.1f, 1.2f));
        if (!clear(a.map, e.b, out.walk, .8f)) {
            out.walk = toward * (d < preferred(e) ? -1.f : 1.f);
            e.routeTime = 0;
        }
    } else {
        if (e.routeTime <= 0)
            route(a, e);
        while (e.waypoint < e.route.size() && dist(p, e.route[e.waypoint]) < .45f)
            ++e.waypoint;
        if (e.waypoint < e.route.size())
            out.walk = unit(flat(e.route[e.waypoint] - p));
    }
    for (auto &c : m.memory)
        if (c.visible && std::abs(c.pos.y - p.y) < 1) {
            float l = dist(c.pos, p);
            if (l > 0 && l < 1.15f)
                out.walk += unit(flat(p - c.pos)) * (1.15f - l);
        }
    V desired = known ? e.last + V{0, m.memory[m.target].aimHeight, 0}
                      : origin + unit(len(out.walk) > .1f ? out.walk : forward(e.yaw + .30f)) * 8;
    if (!known) {
        Cue cue = m.hitBearing.at > m.heard.at ? m.hitBearing : m.heard;
        if (a.now - cue.at < 1.5f)
            desired = origin + cue.bearing * 9;
    }
    if (visible) {
        auto &c = m.memory[m.target];
        float lead = clamp(a.now - c.seenAt + (a.royale && m.weapon == 0 ? d / 37.f : 0), 0.f, .8f);
        desired += c.velocity * lead * a.skill.lead;
    }
    m.aimPoint = lerp(m.aimPoint, desired, decay(a.skill.tracking, dt));
    V gaze = unit(m.aimPoint - origin);
    float turn = a.skill.turn * dt;
    e.yaw += clamp(std::remainder(std::atan2(gaze.x, gaze.z) - e.yaw, 2 * pi), -turn, turn);
    m.pitch += clamp(std::asin(clamp(gaze.y, -1.f, 1.f)) - m.pitch, -turn, turn);
    V bore = forward(e.yaw, m.pitch);
    if (m.dashWait <= 0 && e.b.ground &&
        (m.threatUntil > a.now || (visible && m.reaction <= 0 && (m.pressure > .55f || d < 10)))) {
        V lateral = m.threatUntil > a.now ? m.evadeDir : side;
        V dir = unit(lateral * (float)m.hand + toward * (d < preferred(e) ? -.4f : .28f));
        if (!clear(a.map, e.b, dir, 3.5f))
            dir = -dir;
        if (clear(a.map, e.b, dir, 3.5f) && excess(a, p + dir * 3) < 1)
            out.dodge = dir;
    }
    m.stationary += dt;
    if (m.stationary > .85f) {
        if (dist(m.lastFoot, p) < .5f && len(out.walk) > .2f) {
            e.routeTime = m.nextSweep = 0;
            out.jump = e.b.ground;
            m.hand = -m.hand;
            if (e.waypoint < e.route.size()) {
                m.avoidNode = e.route[e.waypoint];
                m.avoidNodeUntil = a.now + 3.f;
            }
            if (m.move == Move::Travel)
                m.planned = false;
        }
        m.stationary = 0;
        m.lastFoot = p;
    }
    if (m.move == Move::Pickup && m.goalPad >= 0 && len(a.map.supplies[m.goalPad] - p) < 1.35f)
        out.pickup = m.goalPad;
    out.load = m.move == Move::Reload && !m.reload;
    if (visible && m.move == Move::Volley && m.reaction <= 0 && m.reload == 0 && m.trigger == 0 &&
        e.cool <= 0 && a.now - m.memory[m.target].acquired >= a.skill.reaction && dot(bore, gaze) > .985f &&
        a.map.sight(origin, m.aimPoint)) {
        out.burst = true;
        out.shot = bore;
    }
    return out;
}
// Simulation boundary: resolve commands against the real world only AFTER the decision.
void Game::duelAI(Enemy &e, float dt) {
    auto &m = e.mind;
    const auto skill = skills[clamp((int)cfg[NpcSkill], 0, 2)];
    bool royale = rules == Rules::Royale;
    if (m.reload > 0) {
        m.reload = std::max(0.f, m.reload - dt);
        if (!m.reload) {
            if (royale) {
                int k = m.weapon, n = std::min(guns[k].cap - m.mags[k], m.ammo[k]);
                m.mags[k] += n;
                m.ammo[k] -= n;
            } else
                e.rounds = e.type == 2 ? 8 : 5;
        }
    }
    e.think -= dt;
    bool sampled = e.think <= 0;
    if (sampled) {
        sampleScene(*this, e);
        e.think = skill.sample;
    }
    auto old = m.move;
    int former = m.target;
    Motor cmd = thinkAndSteer({world, gameTime, royale ? radius() : 1000.f, royale, skill}, e, dt, sampled);
    if (former >= 0 && m.target >= 0 && m.target != former)
        ++stats.retargets;
    if (old != m.move) {
        stats.covers += m.move == Move::Break;
        stats.flanks += m.move == Move::Flank;
    }
    if (cmd.pickup >= 0)
        take(cmd.pickup, &e);
    int k = m.weapon;
    V origin = e.b.p + V{0, e.b.height * .77f, 0};
    if (cmd.load && (royale ? (m.mags[k] < guns[k].cap && m.ammo[k]) : e.rounds < (e.type == 2 ? 8 : 5))) {
        m.reload = royale ? guns[k].reload : 1.42f;
        ++stats.loads;
        emit(Sound::Reload, origin, e.id);
    }
    if (len(cmd.dodge) > .2f && boost(e.b, cmd.dodge, m.dash, m.dashWait)) {
        m.dashWait += m.random.range(.25f, 1.10f);
        ++stats.dodges;
        emit(Sound::Step, origin, e.id);
        e.routeTime = 0;
    } else if (cmd.jump)
        e.b.v.y = 6.6f;
    if (!m.dash) {
        V v = unit(cmd.walk) * (e.type == 2 ? 7.3f : e.type == 1 ? 7.5f : 8.5f);
        float rate = decay(e.b.ground ? 14.f : 5.5f, dt);
        e.b.v.x = mix(e.b.v.x, v.x, rate);
        e.b.v.z = mix(e.b.v.z, v.z, rate);
    }
    float stride = e.stride;
    e.b.v.y -= 22 * dt;
    world.move(e.b, dt);
    e.stride += len(flat(e.b.v)) * dt * 2.3f;
    if (e.b.ground && int(stride / 5.6f) != int(e.stride / 5.6f))
        emit(Sound::Step, e.b.p + V{0, .18f, 0}, e.id);
    if (!cmd.burst || (royale ? m.mags[k] : e.rounds) <= 0)
        return;
    ++stats.shots;
    m.fired = true;
    e.flash = .08f;
    emit(royale ? (Sound)k : Sound::Enemy, origin, e.id);
    Frame shot = axes(cmd.shot);
    if (royale) {
        --m.mags[k];
        for (int j = 0; j < guns[k].pellets; j++) {
            float a = rng.f() * 2 * pi, r = std::sqrt(rng.f()) * guns[k].spread;
            fireRayOrBolt(e.id, origin, unit(shot.f + shot.r * (r * std::cos(a)) + shot.u * (r * std::sin(a))),
                          k, j == 0);
        }
        m.trigger = guns[k].delay * (k == 0 ? 1.55f : 1.04f);
        if (k == 1) {
            if (m.burst <= 0)
                m.burst = 2 + (int)(m.random.next() % 4);
            if (!--m.burst)
                m.trigger += m.random.range(.20f, .43f);
        }
    } else {
        --e.rounds;
        m.trigger = e.type == 1 ? 1.65f : e.type == 2 ? .63f : .82f;
        V dir = unit(shot.f + shot.r * rng.range(-.025f, .025f) + shot.u * rng.range(-.025f, .025f));
        SurfaceHit surface;
        float t = world.ray(origin, dir, 65,&surface),
              hitAt = raySphere(origin, dir, player.p + V{0, 1.37f, 0}, .48f, t);
        if (hitAt < t) {
            damage(e.type == 1 ? 10.f : e.type == 2 ? 7.f : 6.f, origin);
            t = hitAt;
        } else if(t<65) impact(origin+dir*t,dir,surface,1,false,true);
        tracer(origin,origin+dir*t,1);
    }
}
} // namespace dc
