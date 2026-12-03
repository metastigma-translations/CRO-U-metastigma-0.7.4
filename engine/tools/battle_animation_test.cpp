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
    problems += !cr::battleHoldFinishedOneShotForIdle(0, 0, 0, 18.0f, returnActions);
    problems += cr::battleHoldFinishedOneShotForIdle(0, 0, 0, 17.0f, returnActions);
    problems += cr::battleHoldFinishedOneShotForIdle(3, 0, 0, 18.0f, returnActions);
    problems += cr::battleHoldFinishedOneShotForIdle(0, 0, -1, 18.0f, returnActions);
    problems += cr::battleHoldFinishedOneShotForIdle(0, 0, 4, 18.0f, returnActions);

    // btlact_attack_init: an opposing target and a non-empty move window enable the approach.
    problems += cr::battleApproachEnabled(false, startsAtZero);
    problems += !cr::battleApproachEnabled(true, startsAtZero);
    problems += !cr::battleApproachEnabled(true, delayedWindow);
    problems += cr::battleApproachEnabled(true, noWindow);
    problems += cr::battleApproachEnabled(true, invalidWindow);

    // Target-menu camera move: monotonic smoothstep with zero-velocity endpoints.
    {
        const int frames = 12;
        float previous = cr::targetCameraProgress(0, frames);
        problems += std::fabs(previous) > 1e-6f;
        for (int i = 1; i <= frames; ++i) {
            const float p = cr::targetCameraProgress(i, frames);
            problems += p < previous || p < 0.0f || p > 1.0f;
            previous = p;
        }
        problems += std::fabs(previous - 1.0f) > 1e-6f;
        problems += std::fabs(cr::targetCameraProgress(frames / 2, frames) - 0.5f) > 1e-6f;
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
