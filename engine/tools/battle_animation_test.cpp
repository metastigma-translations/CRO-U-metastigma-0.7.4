#include "assets/battle_data.hpp"
#include "scene/pose.hpp"

#include <cmath>
#include <cstdio>

int main() {
    int problems = 0;

    const cr::BattleAnim noWindow{};
    problems += noWindow.hasMoveWindow();

    cr::BattleAnim startsAtZero;
    startsAtZero.moveStart = 0;
    startsAtZero.moveEnd = 12;
    problems += !startsAtZero.hasMoveWindow();

    cr::BattleAnim delayedWindow;
    delayedWindow.moveStart = 7;
    delayedWindow.moveEnd = 14;
    problems += !delayedWindow.hasMoveWindow();

    cr::BattleAnim invalidWindow;
    invalidWindow.moveStart = 14;
    invalidWindow.moveEnd = 7;
    problems += invalidWindow.hasMoveWindow();

    // A finished return animation whose next slot is idle must keep its final crouched pose
    // as the outgoing side of the get-up blend; otherwise the source clock wraps to frame 0.
    std::vector<cr::Action> returnActions(2);
    returnActions[0].duration = 18.0f;
    returnActions[1].duration = 24.0f;
    problems += !cr::battleHoldFinishedOneShotForIdle(0, 0, 18.0f, returnActions[0].duration);
    problems += cr::battleHoldFinishedOneShotForIdle(0, 0, 17.0f, returnActions[0].duration);
    problems += cr::battleHoldFinishedOneShotForIdle(3, 0, 18.0f, returnActions[0].duration);
    problems += cr::battleHoldFinishedOneShotForIdle(0, 0, 18.0f, 0.0f);

    // btlact_attack_init: an opposing target and a non-empty move window enable the approach.
    problems += cr::battleApproachEnabled(false, startsAtZero);
    problems += !cr::battleApproachEnabled(true, startsAtZero);
    problems += !cr::battleApproachEnabled(true, delayedWindow);
    problems += cr::battleApproachEnabled(true, noWindow);
    problems += cr::battleApproachEnabled(true, invalidWindow);

    // Keep the original 4:3 vertical composition on Vita's wider viewport. Side outpaint makes
    // horizontal framing easier at 16:9; it must not change the vertical FOV or crop the top.
    {
        const cr::BattleCameraFit centred = cr::fitBattleCamera(28.5f, 960.0f / 544.0f, 0, 0, 100, 8);
        problems += std::fabs(centred.fovDegrees - 28.5f) > 1e-4f;
        problems += centred.pullBack > 1e-4f;

        // A high subject in a close target shot widens the vertical FOV, but never narrows
        // an already wider authored camera.
        const cr::BattleCameraFit high = cr::fitBattleCamera(28.5f, 960.0f / 544.0f, 0, 6, 45, 8, 1.25f, 50);
        problems += high.fovDegrees <= 28.5f || high.fovDegrees >= 50.0f;
        const cr::BattleCameraFit authoredWide = cr::fitBattleCamera(40.0f, 960.0f / 544.0f, 0, 0, 100, 8);
        problems += std::fabs(authoredWide.fovDegrees - 40.0f) > 1e-4f;

        // At the same horizontal position, 4:3 needs a larger vertical FOV than Vita's exact 960:544:
        // the wider screen outpaints more scene at the same vertical composition.
        const cr::BattleCameraFit fourThree = cr::fitBattleCamera(28.5f, 4.0f / 3.0f, 25, 0, 60, 5, 1.0f, 50);
        const cr::BattleCameraFit vitaWide = cr::fitBattleCamera(28.5f, 960.0f / 544.0f, 25, 0, 60, 5, 1.0f, 50);
        problems += vitaWide.fovDegrees >= fourThree.fovDegrees - 1e-4f;

        // A very large / close subject uses a limited FOV and pulls the camera back instead
        // of continuing to widen into a distorted ultra-wide shot.
        const cr::BattleCameraFit huge = cr::fitBattleCamera(28.5f, 960.0f / 544.0f, 0, 0, 20, 12, 1.25f, 50);
        problems += std::fabs(huge.fovDegrees - 50.0f) > 1e-4f;
        problems += huge.pullBack <= 0.0f;
    }

    // Solo / Pair selection: orbit from the formation's rear camera to the front party camera.
    // These are the actual sys.evt camera records 12 and 28 (Solo member 0).
    {
        const std::array<float, 3> rearEye{479, 21, 612}, rearTarget{511, 15, 498};
        const std::array<float, 3> frontEye{503, 2, 497}, frontTarget{506, 5, 524};
        std::array<float, 3> eye{}, target{};
        cr::orbitBattleCamera(rearEye, rearTarget, frontEye, frontTarget, 0.0f, eye, target);
        problems += eye != rearEye || target != rearTarget;
        cr::orbitBattleCamera(rearEye, rearTarget, frontEye, frontTarget, 0.5f, eye, target);
        const float dx = eye[0] - target[0], dy = eye[1] - target[1], dz = eye[2] - target[2];
        const float radius = std::sqrt(dx * dx + dy * dy + dz * dz);
        const float yaw = std::atan2(dx, dz) * 57.2957795131f;
        problems += radius < 68.0f || radius > 78.0f;
        problems += yaw > -85.0f || yaw < -105.0f; // midpoint goes around the side, not through the fighters
        problems += std::fabs(target[0] - (rearTarget[0] + frontTarget[0]) * 0.5f) > 1e-4f;
        cr::orbitBattleCamera(rearEye, rearTarget, frontEye, frontTarget, 1.0f, eye, target);
        problems += eye != frontEye || target != frontTarget;

        // Pair camera 30 has the same front-facing side but a slightly different focus point.
        const std::array<float, 3> pairEye{496, 2, 497}, pairTarget{498, 5, 524};
        cr::orbitBattleCamera(rearEye, rearTarget, pairEye, pairTarget, 0.5f, eye, target);
        const float pairYaw = std::atan2(eye[0] - target[0], eye[2] - target[2]) * 57.2957795131f;
        problems += pairYaw > -85.0f || pairYaw < -105.0f;

        // The return to Solo / Pair must retrace the same radial path in reverse.
        // Check every one of the 15 eased simulation ticks, including both endpoints.
        for (int frame = 0; frame <= 15; ++frame) {
            const float forward = cr::targetCameraProgress(frame, 15);
            const float reverse = cr::targetCameraProgress(15 - frame, 15);
            std::array<float, 3> forwardEye{}, forwardTarget{}, reverseEye{}, reverseTarget{};
            cr::orbitBattleCamera(rearEye, rearTarget, frontEye, frontTarget, forward, forwardEye, forwardTarget);
            cr::orbitBattleCamera(frontEye, frontTarget, rearEye, rearTarget, reverse, reverseEye, reverseTarget);
            for (int axis = 0; axis < 3; ++axis) {
                problems += std::fabs(forwardEye[size_t(axis)] - reverseEye[size_t(axis)]) > 1e-3f;
                problems += std::fabs(forwardTarget[size_t(axis)] - reverseTarget[size_t(axis)]) > 1e-3f;
            }
        }
    }

    // Target-menu camera move: monotonic smoothstep with zero-velocity endpoints.
    {
        const int frames = 15;
        float previous = cr::targetCameraProgress(0, frames);
        problems += std::fabs(previous) > 1e-6f;
        for (int i = 1; i <= frames; ++i) {
            const float p = cr::targetCameraProgress(i, frames);
            problems += p < previous || p < 0.0f || p > 1.0f;
            previous = p;
        }
        problems += std::fabs(previous - 1.0f) > 1e-6f;
        // Even durations have one exact midpoint; odd durations have two symmetric middle samples.
        const float middleA = cr::targetCameraProgress(frames / 2, frames);
        const float middleB = cr::targetCameraProgress((frames + 1) / 2, frames);
        problems += std::fabs(middleA + middleB - 1.0f) > 1e-6f;
        problems += cr::targetCameraProgress(1, frames) >= (1.0f / frames);
        problems += cr::targetCameraProgress(frames - 1, frames) <= (float(frames - 1) / frames);
    }

    // Motion changes are primed at the slot change, before the next 20 Hz actor update.
    // The cross-fade must begin half old / half new, reach the new first frame on its
    // second sample, and only then advance the new action's clock.
    {
        std::vector<cr::Action> actions(2);
        actions[0].duration = 30;
        actions[1].duration = 30;
        cr::MotionBlend blend;
        float oldTime = 7.0f;
        problems += blend.step(0, oldTime, 0.0f, actions); // first action: no blend source
        float newTime = 0.0f;
        problems += !blend.step(1, newTime, 0.0f, actions); // prime transition at slot change
        problems += blend.from != 0 || blend.since != 0 || blend.fromTime != 7.0f;
        problems += std::fabs(blend.weight() - 0.5f) > 1e-5f;
        problems += blend.under(actions) != &actions[0];
        problems += !blend.step(1, newTime, 1.0f, actions);
        problems += std::fabs(blend.since - 1.0f) > 1e-5f;
        problems += blend.under(actions) != nullptr; // second sample: new action alone at frame 0
        problems += std::fabs(newTime) > 1e-5f;
        const bool stillBlending = blend.step(1, newTime, 1.0f, actions);
        if (!stillBlending) newTime += 1.0f; // battle's stepBattle advances the new clock after the fade
        problems += stillBlending;
        problems += blend.from != -1 || std::fabs(newTime - 1.0f) > 1e-5f;
    }

    std::printf("battle approach + 2-frame motion blend; %d problems\n", problems);
    return problems ? 1 : 0;
}
