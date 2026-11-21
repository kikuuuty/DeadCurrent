#include "game.hpp"
#include "brain.hpp"
namespace dc {
Game::Game() {
    player.p = {0, 0, -20};
    sounds.reserve(80);
    effects.reserve(512);
    enemies.reserve(16);
    for (size_t i = 0; i < world.supplies.size(); i++)
        items.push_back({world.supplies[i], i == 0 || i == 3});
}
void Game::start(Rules r) {
    rules = r;
    mode = Mode::Playing;
    player = Body{};
    carry = {};
    previousPosition = player.p = {0, .02f, -19};
    yaw = pitch = kick = bob = hit = hurt = aim = flash = swap = reload = cool = dash = dashWait = step =
        intermission = gameTime = 0;
    health = 100;
    armor = 35;
    kills = wave = uid = 0;
    gun = 1;
    for (int i = 0; i < 3; i++) {
        mag[i] = guns[i].cap;
        reserve[i] = guns[i].stock;
    }
    for (auto &i : items)
        i.timer = 0;
    effects.clear();
    wrecks.clear();
    sounds.clear();
    enemies.clear();
    table = {};
    feed.clear();
    bolts.clear();
    stats = {};
    remaining = entrants;
    watch = winner = -1;
    zoneTick = 0;
    duelFrame = 0;
    if (rules == Rules::Royale)
        startRoyale();
    else
        spawn();
}
void Game::spawn() {
    ++wave;
    waveBanner = 2.5f;
    intermission = 0;
    sound(Sound::Wave);
    static const int counts[] = {3, 4, 6, 8};
    static const int roster[][8] = {{0, 1, 0}, {1, 0, 2, 0}, {2, 1, 0, 0, 1, 2}, {2, 1, 0, 2, 0, 1, 2, 0}};
    std::array<V, 8> positions;
    std::copy(world.starts.begin(), world.starts.end(), positions.begin());
    std::stable_sort(positions.begin(), positions.end(),
                     [&](V a, V b) { return len(a - player.p) > len(b - player.p); });
    for (int i = 0; i < counts[wave - 1]; i++) {
        Enemy e;
        e.type = roster[wave - 1][i];
        e.id = ++uid;
        e.previousPosition = e.b.p = positions[i];
        e.b.radius = e.type == 2 ? .58f : .42f;
        e.b.height = e.type == 2 ? 2.45f : 1.93f;
        e.hp = e.maxHP = e.type == 2 ? 210.f : e.type == 1 ? 75.f : 87.f;
        e.cool = rng.range(.8f, 2);
        e.rounds = e.type == 2 ? 8 : 5;
        e.yaw=std::atan2(-e.b.p.x,-e.b.p.z);
        e.mind.aimPoint=e.b.p+forward(e.yaw)*8+V{0,1.3f,0};
        e.mind.random.state=rng.next()|1u;
        e.think = i * .065f;
        enemies.push_back(e);
        sparks(e.b.p + V{0, .9f, 0}, {.1f, .65f, 1}, 12, 2);
    }
}
void Game::sparks(V p, V c, int count, float speed) {
    for (int i = 0; i < count && effects.size() < 510; i++)
        effects.push_back({p,
                           {rng.range(-1, 1) * speed, rng.range(-.3f, 1) * speed, rng.range(-1, 1) * speed},
                           c,
                           0,
                           rng.range(.08f, .34f),
                           rng.range(.025f, .09f)});
}
void Game::switchGun(int i) {
    if (i < 0 || i >= 3 || i == gun)
        return;
    carry.holstered = swap > .17f ? carry.holstered : gun;
    gun = i;
    swap = .32f;
    reload = 0;
    cool = .17f;
    sound(Sound::Click);
}
void Game::shoot() {
    const auto &g = guns[gun];
    carry.shotAge = 0;
    carry.firedGun = gun;
    ++carry.shotNumber;
    // Wrist rise, axial kick and torsion: impulses accumulate during a burst.
    constexpr V impulse[]={{3.8f,1.65f,.74f},{1.65f,1.52f,.40f},{4.15f,2.6f,1.0f}};
    V pulse=impulse[gun];
    pulse.z*=carry.shotNumber%2?1.f:-.70f;
    carry.blowRate+=pulse;
    --mag[gun];
    cool = g.delay;
    flash = .065f;
    Frame a = camera();
    V p = eye();
    if(gun==1){
        auto &shell=carry.cases[carry.shotNumber%carry.cases.size()];
        shell={p+a.apply({mix(.24f,.052f,aim),mix(-.16f,-.081f,aim),mix(.58f,.48f,aim)}),
               player.v+a.apply({1.35f+.10f*(carry.shotNumber%3),1.17f,-.42f}),gameTime,
               14.f+(carry.shotNumber%4)*2.f};
    }
    emit((Sound)gun,p,0,true);
    kick = std::min(.22f, kick + g.kick * cfg[Recoil] * (1 - .35f * aim));
    for (int j = 0; j < g.pellets; j++) {
        float angle = rng.f() * 2 * pi,
              r = std::sqrt(rng.f()) * g.spread * (1 - .63f * aim) * (1 + .35f * len(flat(player.v)) / 8);
        V d = unit(a.f + a.r * (r * std::cos(angle)) + a.u * (r * std::sin(angle)));
        if (rules == Rules::Royale) {
            fireRayOrBolt(0, p, d, gun, j == 0);
            continue;
        }
        SurfaceHit surface;
        float dist = world.ray(p, d, 95.f,&surface);
        Enemy *target = nullptr;
        bool head = false;
        for (auto &e : enemies)
            if (e.hp > 0) {
                for (int h = 0; h < 4; h++) {
                    float rr = e.b.radius * (h == 3 ? .82f : 1.13f);
                    V center=e.b.p+V{0,e.b.height*(.23f+.20f*h),0};
                    float t = raySphere(p, d, center, rr, dist);
                    if (t < dist) {
                        dist = t;
                        target = &e;
                        surface={unit(p+d*t-center),Steel};
                        head = h == 3;
                    }
                }
            }
        V end = p + d * dist;
        if (target) {
            float fall = gun == 2 ? clamp(1.25f - dist / 39, .27f, 1.f) : 1;
            target->hp -= g.damage * fall * (head ? 1.55f : 1);
            target->alert = 1.4f;
            rememberHit(*target,p,gameTime);
            hit = .17f;
            impact(end,d,surface,gun,true,j==0);
            if (target->hp <= 0) {
                ++kills;
                sound(Sound::Kill, target->b.p, false);
                disableRig(*target);
            }
        } else if (dist < 95)
            impact(end,d,surface,gun,false,j==0);
        if(!j)tracer(p,end,gun);
    }
}
void Game::damage(float n, V from) {
    if (mode != Mode::Playing)
        return;
    if (rules == Rules::Royale) {
        deal(yard, 0, n, from);
        return;
    }
    float shield = std::min(armor, n * .7f);
    armor -= shield;
    health = std::max(0.f, health - n + shield);
    hurt = .6f;
    V d = from - player.p;
    damageAngle = std::atan2(d.x, d.z) - yaw;
    sound(Sound::Hurt);
    if (health <= 0) {
        mode = Mode::Lost;
        sound(Sound::Wave);
    }
}
void Game::take(int n, Enemy *e) {
    Item &i = items[n];
    if (i.timer > 0)
        return;
    if (e) {
        if (rules == Rules::Royale) {
            if (i.armor)
                e->mind.armor = std::min(100.f, e->mind.armor + 55);
            else
                for (int k = 0; k < 3; k++)
                    e->mind.ammo[k] = std::min(guns[k].stock * 2, e->mind.ammo[k] + guns[k].cap * 2);
            ++stats.collects;
        } else {
            e->rounds = 8;
            e->hp = std::min(e->maxHP, e->hp + 32);
        }
        auto& pad=e->mind.pads[n];pad.state=PadMemory::Empty;pad.observed=gameTime;pad.due=gameTime+(i.armor?17.f:11.f);
        e->mind.collected=true;
    } else if (i.armor) {
        if (armor >= 100)
            return;
        armor = std::min(100.f, armor + 55);
    } else {
        bool need = false;
        for (int k = 0; k < 3; k++) {
            need |= reserve[k] < guns[k].stock * 2;
            reserve[k] = std::min(guns[k].stock * 2, reserve[k] + guns[k].cap * 2);
        }
        if (!need)
            return;
    }
    i.timer = i.armor ? 17.f : 11.f;
    emit(Sound::Supply,i.p+V{0,.71f,0},e?e->id:0,!e);
    sparks(i.p + V{0, .7f, 0}, {.2f, .95f, 1}, 11, 2);
}
void Game::tick(float dt, const Input &in) {
    if (mode != Mode::Playing)
        return;
    previousPosition = player.p;
    for (auto &e : enemies)
        e.previousPosition = e.b.p;
    time += dt;
    gameTime += dt;
    if (health > 0)
        playerTick(dt, in);
    for (size_t i = 0; i < items.size(); i++) {
        items[i].timer = std::max(0.f, items[i].timer - dt);
        if (health > 0 && len(player.p - items[i].p) < 1.35f)
            take((int)i);
    }
    if (rules == Rules::Royale)
        royaleTick(dt, in);
    else
        for (auto &e : enemies)
            if (e.hp > 0 && mode == Mode::Playing)
                duelAI(e, dt);
    std::erase_if(enemies, [](auto &e) { return e.hp <= 0; });
    for (auto &e : enemies)
        animatePatrol(e, world, dt);
    tickEffects(dt);
    if (rules == Rules::Waves && enemies.empty() && mode == Mode::Playing) {
        if (wave == waves) {
            mode = Mode::Won;
            sound(Sound::Wave);
        } else if ((intermission += dt) > 2.6f) {
            health = std::min(100.f, health + 24);
            spawn();
        }
    }
}
bool Game::boost(Body &b, V dir, float &duration, float &wait) {
    if (wait > 0 || len(flat(dir)) < .2f)
        return false;
    V v = unit(flat(dir)) * 18;
    b.v.x = v.x;
    b.v.z = v.z;
    if (b.ground) {
        b.v.y = 3.6f;
        b.ground = false;
    }
    duration = .19f;
    wait = 1.10f;
    return true;
}
void Game::playerTick(float dt, const Input &in) {
    carry.previousReload = reload;
    carry.previousShotAge=carry.shotAge;
    carry.shotAge=std::min(10.f,carry.shotAge+dt);
    auto down = [dt](float &t) { t = std::max(0.f, t - dt); };
    down(cool);
    down(flash);
    down(hit);
    down(hurt);
    down(swap);
    down(dash);
    down(dashWait);
    down(waveBanner);
    if (in.weapon >= 0)
        switchGun(in.weapon);
    else if (in.cycle)
        switchGun((gun + 3 + (in.cycle > 0 ? 1 : -1)) % 3);
    aim = mix(aim, in.ads && reload <= 0 && swap <= 0 ? 1.f : 0.f, decay(16, dt));
    float sens = mix(1, cfg[AdsSense], aim);
    yaw = std::remainder(yaw + in.turn * sens, 2 * pi);
    pitch = clamp(pitch + in.tilt * sens, -1.47f, 1.47f);
    kick *= std::exp(-12 * dt);
    Frame f = rotation(yaw);
    V input = f.r * in.side + f.f * in.walk;
    float s = std::min(1.f, len(input));
    V wish = unit(input) * s * cfg[Speed] * mix(in.sprint ? cfg[Sprint] : 1.f, cfg[AdsWalk], aim);
    if (in.dodge && boost(player, input, dash, dashWait))
        emit(Sound::Step,eye(),0,true);
    if (!dash) {
        V dv = wish - flat(player.v);
        float change = cfg[Accel] * dt * (player.ground ? 1 : cfg[Air]);
        if (s > 0 || player.ground)
            player.v += unit(dv) * std::min(len(dv), change);
    }
    if (in.jump && player.ground) {
        player.v.y = cfg[Jump];
        player.ground = false;
        emit(Sound::Step,eye(),0,true);
    }
    player.v.y -= 22 * dt;
    world.move(player, dt);
    if (player.ground) {
        float travel = len(flat(player.v)) * dt;
        bob += travel * 1.8f;
        step += travel;
        if (step > 2.45f) {
            emit(Sound::Step,player.p+V{0,.18f,0},0,true);
            step = 0;
        }
    }
    if (reload > 0) {
        const float before = reload;
        down(reload);
        const auto &k = reloadBeats[gun];
        auto crossed = [&](float marker) {
            const float remaining = (1-marker)*guns[gun].reload;
            return before > remaining && reload <= remaining;
        };
        if (crossed(k.release)) sound(Sound::Unlatch);
        if (crossed(k.seat)) sound(static_cast<Sound>(int(Sound::CellSeat)+gun));
        if (crossed(k.lock)) sound(static_cast<Sound>(int(Sound::CellLock)+gun));
        if (reload <= 0) {
            int n = std::min(guns[gun].cap - mag[gun], reserve[gun]);
            reserve[gun] -= n;
            mag[gun] += n;
        }
    } else if ((in.reload || (in.fire && mag[gun] == 0)) && mag[gun] < guns[gun].cap && reserve[gun] > 0 &&
               swap <= 0) {
        reload = guns[gun].reload;
        ++carry.reloadCount[gun];
        emit(Sound::Reload,eye(),0,true);
    } else if ((gun == 1 ? in.fire : in.press) && cool <= 0 && swap <= 0 && mag[gun] > 0)
        shoot();
    animatePlayer(*this, in, dt);
}
} // namespace dc
