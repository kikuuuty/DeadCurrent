#pragma once
#include "math.hpp"

namespace dc {
struct World;
struct Game;
struct Enemy;
struct Input;

// Fixed-tick, cosmetic state. A stance foot is stored in WORLD space so that
// sidestepping, turning on the spot and rendering between ticks can't slide it.
struct ContactFoot {
    V from{}, to{}, p{}, previous{};
    bool swinging = false;
};
struct ChassisPose {
    float pelvisYaw{}, pitch{}, roll{}, lift{}, weight{}, turretYaw{}, turretPitch{};
};
struct PatrolMotion {
    bool initialized = false, grounded = false;
    float phase{}, vertical{}, compression{}, springSpeed{};
    V speed{};
    ChassisPose pose{}, previous{};
    std::array<ContactFoot, 4> feet{};
};
struct CarryPose {
    V offset{}, angles{}; // offsets in camera space; angles = yaw, pitch, roll
};
struct PlayerMotion {
    CarryPose pose{}, previous{};
    V offsetRate{}, angleRate{};
    float vertical{}, sprint{}, stepPhase{}, settle{}, settleRate{};
    bool grounded = false;
    int holstered = 1;
    float shotAge = 10, previousShotAge = 10;
    V blow{}, blowRate{}, previousBlow{};
    unsigned shotNumber = 0;
    int firedGun = -1;
    unsigned reloadCount[3]{};
    float previousReload = 0;
    struct Ejecta {
        V p{}, v{};
        float at = -10, spin = 0;
    };
    std::array<Ejecta, 6> cases{};
};
// Animation and foley share the same normalized edit points, independent of FPS.
struct ReloadBeats {
    float release, gather, align, seat, lock, recover;
};
inline constexpr ReloadBeats reloadBeats[] = {
    {.165f, .30f, .43f, .555f, .745f, .82f},
    {.20f, .32f, .475f, .615f, .825f, .865f},
    {.245f, .37f, .52f, .69f, .84f, .90f},
};
inline float eased(float t) {
    t = sat(t);
    return t * t * (3 - 2 * t);
}
inline float angleMix(float a, float b, float t) {
    return a + std::remainder(b - a, 2 * pi) * t;
}
void animatePatrol(Enemy &, const World &, float dt);
void animatePlayer(Game &, const Input &, float dt);
} // namespace dc
