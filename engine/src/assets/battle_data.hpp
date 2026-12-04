#pragma once
// Battle data: the monster table and enemy groups from sys.evt (gameapp_init points globals at
// its header's sections), and the per-map encounter tables of the area files (fldencount_*).

#include <algorithm>
#include <array>
#include <cstdint>
#include <cmath>
#include <string>
#include <vector>

namespace cr {

class EventFile;

// A 204-byte row of sys.evt section 12 (header +0x30), read by read_btlcpl / btl_enemy_init_lv.
struct MonsterDef {
    int id = 0;               // 1-based, as groups name it
    uint32_t hp = 0;          // +0, plus 200 (strong growth) or 30 per level
    uint32_t exp = 0;         // +4, plus level squared
    uint32_t genePoints = 0;  // +8, plus 15 or 10 per level
    int model = -1;           // +12: kBattleModelFile index, -1 = unused row
    int size = 0;             // +26: size class 1-5, the digits of the formation code
    int rawSize = 0;          // +26 as the file has it (eff3d_set_btl's scale)
    bool strongGrowth = false; // +28
    int level = 0;            // +32: fixed level, <= 0 = from the party's
    int atk = 0, grd = 0, spd = 0, lck = 0; // +38..+44, plus 12/10/8/9 or 6/4/5/4 per level
    float scaleXZ = 1.0f, scaleY = 1.0f; // +0x46 / +0x48, hundredths: the model's size (read_btlcpl)
    std::array<uint8_t, 220> raw{};

    // The stats at level `lv` (Omega's read_btlcpl)
    uint32_t hpAt(int lv) const { return hp + uint32_t(lv) * (strongGrowth ? 150 : 25); }
    uint32_t expAt(int lv) const { return std::max<uint32_t>(1, (uint32_t(lv * lv) + exp) / 10); }
    uint32_t genePointsAt(int lv) const { return genePoints + uint32_t(lv) * (strongGrowth ? 15 : 10); }
    int atkAt(int lv) const { return atk + lv * (strongGrowth ? 10 : 7); }
    int grdAt(int lv) const { return grd + lv * (strongGrowth ? 8 : 3); }
    int spdAt(int lv) const { return spd + lv * (strongGrowth ? 6 : 4); }
    int lckAt(int lv) const { return lck + lv * (strongGrowth ? 7 : 3); }
};

// One group a map can meet: 12 bytes of an encounter table.
struct EncounterGroup {
    int group = 0;       // 1-based enemy group
    int minLevel = 0;    // only when the party's average level is at least this
    int extra = -1;      // +12, kept for the battle (G+0x354c2)
    int weight = 0;      // relative chance among the eligible groups
    int firstStrike = 0; // % the party strikes first (50 with gene 171)
    int ambush = 0;      // % the enemy strikes first (none with gene 172)
};

struct EncounterTable {
    int stage = -1;      // kBattleStageFile index; -1 = no encounters on this map
    int distance = 0;    // units walked between checks, / 10
    int rate = 0;        // % chance at a check; +5 after each miss, back to this after a battle
    std::vector<EncounterGroup> groups;
};

// One of a battle model's 13 action slots (sys.evt section 13, 18 bytes; btlanm_get_*): slot k
// plays the package's action k + 1. Frames: loop range (0, 0 = the whole action), when the
// actor moves, when hits land.
struct BattleAnim {
    int loopStart = 0, loopEnd = 0, moveStart = 0, moveEnd = 0, hit = 0, hit2 = 0;
    // btlanm_get_move_cnt (moveEnd - moveStart): btlmove_prc moves the actor only while it counts down
    bool hasMoveWindow() const { return moveEnd > moveStart; }
};
// btlact_attack_init: the selected model slot's authored movement window drives the approach.
// The native attack setup selects slot 8 and runs its move window; the action's motion byte is not
// a gate for this movement.
inline bool battleApproachEnabled(bool opposingTarget, const BattleAnim& animation) {
    return opposingTarget && animation.hasMoveWindow();
}

// Keep a completed one-shot's final pose under the idle blend instead of wrapping to frame 0.
inline bool battleHoldFinishedOneShotForIdle(int outgoingNextSlot, int idleSlot, float outgoingTime, float outgoingDuration) {
    return outgoingNextSlot == idleSlot && outgoingDuration > 0.0f &&
           outgoingTime >= std::max(outgoingDuration, 1.0f);
}
constexpr int kBattleAnimSlots = 16; // 13 for most models, up to 15 for the bosses

// A battle camera (sys.evt section 15, 32 bytes; btlcamera_set): eye and target in stage units
// (10000-based values are relative to an actor), then timing.
struct BattleCamera {
    int eye[3] = {}, target[3] = {};
    int16_t raw[16] = {};
};

// A sphere around the subject model, projected into the current camera plane, determines whether
// a close battle view needs a wider FOV or a small camera pull-back.
struct BattleCameraFit {
    float fovDegrees = 28.5f;
    float pullBack = 0.0f;
};

inline BattleCameraFit fitBattleCamera(float baseFovDegrees, float aspect, float centerRight, float centerUp,
                                       float depth, float radius, float margin = 1.25f, float maxFovDegrees = 50.0f) {
    BattleCameraFit out{baseFovDegrees, 0.0f};
    if (!std::isfinite(baseFovDegrees) || !std::isfinite(aspect) || !std::isfinite(centerRight) ||
        !std::isfinite(centerUp) || !std::isfinite(depth) || !std::isfinite(radius) ||
        aspect <= 0.0f || depth <= 0.0f || radius < 0.0f || baseFovDegrees <= 0.0f || baseFovDegrees >= 179.0f)
        return out;

    const float r = radius * std::max(1.0f, margin);
    const float nearest = std::max(0.001f, depth - r);
    const float verticalTangent = (std::fabs(centerUp) + r) / nearest;
    const float horizontalTangent = (std::fabs(centerRight) + r) / (nearest * aspect);
    constexpr float kRadToDeg = 57.29577951308232f;
    const float required = 2.0f * std::atan(std::max(verticalTangent, horizontalTangent)) * kRadToDeg;
    const float cap = std::max(baseFovDegrees, maxFovDegrees);
    out.fovDegrees = std::max(baseFovDegrees, std::min(required, cap));

    // If even the capped FOV cannot contain the subject, preserve the authored view direction
    // and move its eye backwards until the sphere plus margin fits inside the frustum.
    if (required > out.fovDegrees + 1e-4f) {
        const float tanHalf = std::tan(out.fovDegrees / kRadToDeg * 0.5f);
        if (tanHalf > 1e-4f) {
            const float needVertical = (std::fabs(centerUp) + r) / tanHalf;
            const float needHorizontal = (std::fabs(centerRight) + r) / (aspect * tanHalf);
            out.pullBack = std::max(0.0f, r + std::max(needVertical, needHorizontal) - depth);
        }
    }
    return out;
}

// Battle-menu camera travel uses a fixed simulation-frame duration with smooth start/stop.
inline float targetCameraProgress(int frame, int frames) {
    if (frames <= 0) return 1.0f;
    const float t = std::clamp(float(frame) / float(frames), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
// Move the camera between two battle framings on a spherical arc around the interpolated focus.
inline void orbitBattleCamera(const std::array<float, 3>& fromEye, const std::array<float, 3>& fromTarget,
                             const std::array<float, 3>& toEye, const std::array<float, 3>& toTarget,
                             float progress, std::array<float, 3>& eye, std::array<float, 3>& target) {
    const float t = std::clamp(progress, 0.0f, 1.0f);
    if (t <= 0.0f) { eye = fromEye; target = fromTarget; return; }
    if (t >= 1.0f) { eye = toEye; target = toTarget; return; }
    std::array<float, 3> a{}, b{};
    float flatA2 = 0.0f, flatB2 = 0.0f, radiusA2 = 0.0f, radiusB2 = 0.0f;
    for (int i = 0; i < 3; ++i) {
        a[size_t(i)] = fromEye[size_t(i)] - fromTarget[size_t(i)];
        b[size_t(i)] = toEye[size_t(i)] - toTarget[size_t(i)];
        radiusA2 += a[size_t(i)] * a[size_t(i)];
        radiusB2 += b[size_t(i)] * b[size_t(i)];
    }
    flatA2 = a[0] * a[0] + a[2] * a[2];
    flatB2 = b[0] * b[0] + b[2] * b[2];
    const float radiusA = std::sqrt(radiusA2), radiusB = std::sqrt(radiusB2);
    if (radiusA < 1e-4f || radiusB < 1e-4f) {
        for (int i = 0; i < 3; ++i) {
            target[size_t(i)] = fromTarget[size_t(i)] + (toTarget[size_t(i)] - fromTarget[size_t(i)]) * t;
            eye[size_t(i)] = fromEye[size_t(i)] + (toEye[size_t(i)] - fromEye[size_t(i)]) * t;
        }
        return;
    }
    constexpr float tau = 6.28318530718f;
    const float yawA = std::atan2(a[0], a[2]), yawB = std::atan2(b[0], b[2]);
    const float pitchA = std::atan2(a[1], std::sqrt(flatA2)), pitchB = std::atan2(b[1], std::sqrt(flatB2));
    const float yaw = yawA + std::remainder(yawB - yawA, tau) * t;
    const float pitch = pitchA + (pitchB - pitchA) * t;
    const float radius = radiusA + (radiusB - radiusA) * t;
    const float flat = radius * std::cos(pitch);
    for (int i = 0; i < 3; ++i)
        target[size_t(i)] = fromTarget[size_t(i)] + (toTarget[size_t(i)] - fromTarget[size_t(i)]) * t;
    eye = {target[0] + std::sin(yaw) * flat, target[1] + std::sin(pitch) * radius,
           target[2] + std::cos(yaw) * flat};
}

class BattleData {
public:
    bool load(const std::string& dataDir); // sys.evt
    bool loaded() const { return !monsters_.empty(); }
    const MonsterDef* monster(int id) const; // 1-based
    // The (up to) three monster ids of a 1-based group; 0 = empty slot
    std::array<int, 3> group(int id) const;
    int groupCount() const { return int(groups_.size()); }
    int monsterCount() const { return int(monsters_.size()); }
    // read_btlcpl: the formation (kBattlePosition row) for these monsters, -1 if the game has none
    int formation(const std::array<int, 3>& ids) const;
    // Action slot `slot` of battle model `model` (kBattleModelFile index); zeros if none
    BattleAnim anim(int model, int slot) const;
    const BattleCamera* camera(int id) const;
    int cameraCount() const { return int(cameras_.size()); }

private:
    std::vector<MonsterDef> monsters_;
    std::vector<std::array<int, 3>> groups_;
    std::vector<std::array<BattleAnim, kBattleAnimSlots>> anims_;
    std::vector<BattleCamera> cameras_;
};

// The encounter table of `mapNumber` in the loaded area file (header +0x14: u32 per map of the
// area -> u16 stage (0xFFFF none), s16 distance, s16 rate, u16, then 12-byte groups up to 128
// ending with a 0xFFFF group). False if the map has none.
bool encounterTable(const EventFile& events, int mapNumber, EncounterTable& out);

} // namespace cr
