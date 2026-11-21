#pragma once
#include "world.hpp"
#include "motion.hpp"
#include <string_view>
namespace dc {
struct Option {
    const char *name;
    float initial, lo, hi, step;
};
enum Opt {
    Res,
    Fullscreen,
    Vsync,
    Fov,
    Mouse,
    Pad,
    Deadzone,
    Volume,
    Quality,
    Taa,
    Ao,
    Ssr,
    BloomOn,
    Blur,
    Dof,
    Exposure,
    BloomPower,
    AoPower,
    BlurPower,
    Focus,
    Speed,
    Accel,
    Jump,
    Air,
    AdsSense,
    Recoil,
    Shake,
    Sprint,
    AutoExpose,
    AdaptSpeed,
    TaaMix,
    ReflectPower,
    FocusPower,
    AdsZoom,
    AdsWalk,
    NpcSkill,
    OptCount
};
inline constexpr Option opts[] = {{"RESOLUTION", 1, 0, 3, 1},
                                  {"BORDERLESS", 0, 0, 1, 1},
                                  {"VSYNC", 1, 0, 1, 1},
                                  {"VERTICAL FOV", 72, 50, 105, 1},
                                  {"MOUSE GAIN", 1, .1f, 4, .1f},
                                  {"PAD LOOK", 2.4f, .5f, 6, .1f},
                                  {"STICK DEADZONE", .16f, .02f, .45f, .01f},
                                  {"MASTER AUDIO", .65f, 0, 1, .05f},
                                  {"EFFECT QUALITY", 1, 0, 2, 1},
                                  {"TEMPORAL AA", 1, 0, 1, 1},
                                  {"AMBIENT OCCLUSION", 1, 0, 1, 1},
                                  {"SCREEN REFLECTION", 1, 0, 1, 1},
                                  {"BLOOM", 1, 0, 1, 1},
                                  {"MOTION BLUR", 0, 0, 1, 1},
                                  {"DEPTH OF FIELD", 0, 0, 1, 1},
                                  {"EXPOSURE BIAS", 1, .3f, 2.5f, .1f},
                                  {"BLOOM ENERGY", .15f, 0, .8f, .05f},
                                  {"AO STRENGTH", .7f, 0, 1.5f, .1f},
                                  {"SHUTTER", .35f, .05f, 1, .05f},
                                  {"FOCUS DISTANCE", 12, 2, 40, 1},
                                  {"RUN SPEED", 7.8f, 4, 14, .2f},
                                  {"ACCELERATION", 65, 15, 140, 5},
                                  {"JUMP IMPULSE", 8.1f, 4, 13, .2f},
                                  {"AIR CONTROL", .22f, .05f, .8f, .05f},
                                  {"ADS LOOK SCALE", .55f, .15f, 1, .05f},
                                  {"RECOIL SCALE", 1, 0, 2, .1f},
                                  {"CAMERA BOB", .55f, 0, 1.5f, .1f},
                                  {"SPRINT SCALE", 1.40f, 1.05f, 1.9f, .05f}};
inline constexpr Option opticsOptions[] = {{"AUTO EXPOSURE", 1, 0, 1, 1},
                                           {"ADAPTATION RATE", 2, .25f, 5, .25f},
                                           {"HISTORY WEIGHT", .86f, .2f, .95f, .05f},
                                           {"REFLECTION MIX", .85f, .15f, 1, .05f},
                                           {"LENS APERTURE", 1, .2f, 2, .1f},
                                           {"ADS FOV SCALE", .69f, .4f, .9f, .025f},
                                           {"ADS SPEED SCALE", .55f, .25f, .9f, .05f},
                                           {"NPC SKILL", 1, 0, 2, 1}};
static_assert(std::size(opts) + std::size(opticsOptions) == OptCount);
inline const Option &option(int i) {
    return i < AutoExpose ? opts[i] : opticsOptions[i - AutoExpose];
}
struct Settings {
    float v[OptCount]{};
    Settings() {
        for (int i = 0; i < OptCount; i++)
            v[i] = option(i).initial;
    }
    float operator[](Opt i) const { return v[i]; }
};
enum class Mode { Title, Playing, Paused, Settings, Lost, Won };
enum class Rules { Royale, Waves };
constexpr int entrants = 5, yard = -1;
inline constexpr const char *callsign(int n) {
    constexpr const char *names[] = {"YOU", "ROOK", "LARK", "ANVIL", "SWITCH"};
    return n >= 0 && n < entrants ? names[n] : "SURGE";
}
struct Standing {
    int frags = 0, place = 0, killer = -2;
};
struct Frag {
    int by, victim;
    float at;
};
struct DuelStats {
    int shots = 0, botHitsBot = 0, botFrags = 0, dodges = 0, retargets = 0, loads = 0, collects = 0, flanks = 0,
        covers = 0;
};
struct Contact {
    V pos{}, velocity{};
    float at = -100, seenAt = -100, acquired = 0;
    bool visible = false;
    float aimHeight = 1.35f;
};
struct Bolt {
    V p, v;
    int by;
    float life;
    unsigned serial = 0;
};
enum class Move { Sweep, Close, Flank, Break, Orbit, Volley, Reload, Travel, Pickup, Inward };
enum class Intent { Hunt, Fight, Recover, Refit, Disengage, Rotate, Count };
struct PadMemory {
    enum State { Unknown, Present, Empty } state = Unknown;
    float observed = -100, due = -1, avoidUntil = 0;
    bool inView = false;
};
struct Cue {
    V bearing{};
    float at = -100;
    bool strong = false;
};
struct Routine {
    std::array<Move, 10> steps{};
    int length = 0, index = 0;
};
struct DuelMind {
    std::array<Contact, entrants> memory{};
    std::array<PadMemory, 5> pads{};
    Cue heard{}, hitBearing{};
    Rng random{};
    Intent intent = Intent::Hunt;
    Routine routine{};
    float since = -100, actionStart = 0, pitch = 0, traceSeen = -100, threatUntil = -1, heardShot = -100;
    V tracePos{}, evadeDir{};
    unsigned traceSerial = 0;
    int goalPad = -1, goalTarget = -1, goalsChanged = 0, replans = 0, supplyTrips = 0, recoveries = 0;
    std::array<float, (int)Intent::Count> retryAfter{};
    bool fired = false, collected = false, planned = false;
    bool exitAfterPickup = false;
    float avoidNodeUntil = -1;
    V avoidNode{};
    int target = -1, weapon = 1, burst = 0, hand = 1, exposed = 0;
    int mags[3]{14, 32, 7}, ammo[3]{28, 64, 14};
    V aimPoint{}, lastFoot{};
    float armor = 35, reaction = 0, pressure = 0, reload = 0, trigger = 0, dash = 0, dashWait = 0,
          weaponLock = 0, stationary = 0, nextSweep = 0;
    Move move = Move::Sweep;
};
enum class Sound { Pistol, Rifle, Scatter, Reload, Impact, Step, Supply, Enemy, Hurt, Click, Kill, Wave,
                   Unlatch, CellSeat, MagSeat, CassetteSeat, CellLock, MagLock, CassetteLock,
                   StoneHit, JointPop, CoreBurst, Count };
struct Noise {
    Sound sound;
    V p;
    bool local;
};
struct Input {
    float side{}, walk{}, turn{}, tilt{};
    bool jump{}, sprint{}, fire{}, press{}, ads{}, reload{}, dodge{};
    int weapon = -1, cycle = 0;
};
struct Gun {
    const char *name;
    int cap, stock, pellets;
    float damage, delay, reload, spread, kick;
};
inline constexpr Gun guns[] = {{"ARC / 9", 14, 84, 1, 34, .225f, 1.05f, .004f, .045f},
                               {"MK / 41", 32, 160, 1, 19, .092f, 1.48f, .018f, .023f},
                               {"BREACH / 8", 7, 35, 9, 12, .76f, 1.78f, .085f, .096f}};
struct Enemy {
    PatrolMotion motion;
    DuelMind mind;
    bool duelist = false;
    V previousPosition{};
    Body b;
    V last{}, dest{};
    int type = 0, id = 0, rounds = 0;
    float hp = 0, maxHP = 0, cool = 0, think = 0, routeTime = 0, flash = 0, yaw = 0, stride = 0, alert = 0;
    std::vector<V> route;
    size_t waypoint = 0;
};
struct Item {
    V p;
    bool armor;
    float timer = 0;
};
enum class FxKind { Mote, Spark, Dust, Flame, Shard, Flash, Mark, Tracer };
struct Fx {
    V p, v, color;
    float age, life, size;
    FxKind kind = FxKind::Mote;
    float seed=0;
    V direction{};
    Mesh mesh=Mesh::Greave;
};
struct Wreck { Enemy rig; float age=0, vent=0, lean=1; int stage=0; };
inline constexpr float ruptureAt=1.05f;
inline Frame wreckTilt(const Wreck &w) {
    float slump=eased(w.age/.79f);
    Frame yaw=rotation(w.rig.yaw), pitch=rotation(0,-.54f*slump);
    float roll=w.lean*.37f*slump;
    Frame local{{std::cos(roll),std::sin(roll),0},{-std::sin(roll),std::cos(roll),0},{0,0,1}};
    return {yaw.apply(local.apply(pitch.r)),yaw.apply(local.apply(pitch.u)),yaw.apply(local.apply(pitch.f))};
}
inline V wreckPoint(const Wreck &w,V local){
    return w.rig.b.p+wreckTilt(w).apply(local*(w.rig.b.height/1.95f))-V{0,.20f*eased(w.age/.79f),0};
}
struct Game {
    PlayerMotion carry;
    World world;
    Settings cfg;
    Mode mode = Mode::Title, back = Mode::Title;
    Body player;
    V previousPosition{};
    float yaw = 0, pitch = 0, health = 100, armor = 30, aim = 0, kick = 0, bob = 0, hit = 0, hurt = 0,
          damageAngle = 0, flash = 0, swap = 0, reload = 0, cool = 0, dash = 0, dashWait = 0, step = 0,
          time = 0, intermission = 0, waveBanner = 0, gameTime = 0;
    int gun = 1, mag[3]{}, reserve[3]{}, wave = 0, kills = 0, uid = 0;
    static constexpr int waves = 4;
    std::vector<Enemy> enemies;
    std::vector<Item> items;
    std::vector<Fx> effects;
    std::vector<Wreck> wrecks;
    Rng fxRandom;
    std::vector<Noise> sounds;
    Rng rng;
    Rules rules = Rules::Royale;
    std::array<Standing, entrants> table{};
    std::vector<Frag> feed;
    std::vector<Bolt> bolts;
    DuelStats stats;
    int remaining = entrants, watch = -1, winner = -1;
    unsigned duelFrame = 0;
    unsigned boltSerial = 0;
    float viewAspect = 16.f / 9;
    float zoneTick = 0;
    static constexpr float closeAt = 32;
    float radius() const { return std::max(.65f, 34.f - .62f * std::max(0.f, gameTime - closeAt)); }
    bool observing() const { return rules == Rules::Royale && health <= 0; }
    const Enemy *rival(int id) const;
    const Body *body(int id) const;
    V spectatorEye() const;
    Game();
    void start(Rules r = Rules::Royale);
    void startRoyale();
    void duelAI(Enemy &, float dt);
    void playerTick(float dt, const Input &in);
    void royaleTick(float dt, const Input &in);
    void emit(Sound sound, V pos, int source, bool local = false);
    float traceShot(int shooter, V p, V d, int weapon, bool tracer, float limit = 78.f);
    void fireRayOrBolt(int shooter, V p, V d, int weapon, bool tracer);
    void deal(int by, int victim, float amount, V from);
    void eliminated(int by, int victim);
    bool boost(Body &, V dir, float &duration, float &wait);
    void spawn();
    void tick(float dt, const Input &in);
    void shoot();
    void damage(float amount, V from);
    void take(int index, Enemy *e = nullptr);
    void sound(Sound s, V p = {}, bool local = true) {
        if (sounds.size() < 80)
            sounds.push_back({s, p, local});
    }
    V eye() const { return player.p + V{0, 1.58f + .032f * std::sin(bob) * cfg[Shake] * (1 - aim), 0}; }
    Frame camera() const { return rotation(yaw, clamp(pitch + kick, -1.53f, 1.53f)); }
    void sparks(V p, V color, int count, float speed);
    void impact(V point, V incoming, SurfaceHit surface, int weapon, bool armor, bool audible);
    void tracer(V start,V end,int weapon);
    void disableRig(const Enemy &e);
    void tickEffects(float dt);
    void switchGun(int i);
};
} // namespace dc
