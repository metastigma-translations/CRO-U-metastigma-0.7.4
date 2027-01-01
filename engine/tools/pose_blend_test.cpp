// The motion cross-fade (mdl_set_act_motion / mdl_actctl_prc / __mceActionSegment_calcBlendTransform)
// and actions with empty segments past the last node (c111's warp crystal)
#include "scene/pose.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
bool near(float a, float b, float e = 1e-4f) { return std::fabs(a - b) <= e; }

// One node; a constant translation x and a Z turn (Euler XYZ, turns) keyed at frames 0 and 10
cr::Action action(float tx, float turn, size_t segments = 1) {
    cr::Action a;
    a.duration = 10;
    a.segments.resize(segments);
    cr::Track t, r;
    t.type = 1, t.comps = 3, r.type = 5, r.comps = 3;
    for (float f : {0.0f, 10.0f}) {
        cr::Key k;
        k.time = f, k.mode = 1, k.n = 1;
        k.v[0] = tx;
        t.keys.push_back(k);
        k.v[0] = 0, k.v[2] = turn;
        r.keys.push_back(k);
    }
    a.segments[0] = {t, r};
    return a;
}

float zTurn(const cr::NodePose& p) { return std::atan2(p.cols[0][1], p.cols[0][0]) / 6.28318530718f; }
float rotationDistanceDegrees(const cr::NodePose& a, const cr::NodePose& b) {
    float trace = 0.0f;
    for (int c = 0; c < 3; ++c)
        for (int r = 0; r < 3; ++r) trace += a.cols[c][r] * b.cols[c][r];
    return std::acos(std::clamp((trace - 1.0f) * 0.5f, -1.0f, 1.0f)) * 57.2957795131f;
}
} // namespace

int main() {
    int bad = 0;
    cr::Skeleton sk;
    sk.nodes.resize(1);
    const std::vector<cr::Action> acts = {action(2, 0), action(6, 0.25f)};
    std::vector<cr::NodePose> p;
    // half and half: translations summed by weight, rotations slerped
    cr::computeBlendedLocalPoses(sk, &acts[0], 0, &acts[1], 0, 0.5f, p);
    bad += !near(p[0].t[0], 4) || !near(zTurn(p[0]), 0.125f) || !near(p[0].s[0], 1);
    // A battle slot can change after the actor's time has advanced this tick. The blend
    // must use that outgoing pose, not MotionBlend::lastTime from before the tick.
    cr::MotionBlend switched;
    switched.lastAction = 0;
    switched.lastTime = 3.0f;
    switched.begin(1, 4.0f, acts);
    bad += switched.from != 0 || !near(switched.fromTime, 4.0f) || switched.lastAction != 1;
    // Native DF4 >= 0x2710 direct-next: discard the old under-motion, but keep the new
    // current action as the source for any immediately following explicit motion change.
    cr::MotionBlend direct;
    direct.lastAction = 1;
    direct.lastTime = 9.0f;
    direct.from = 0;
    direct.fromTime = 4.0f;
    direct.since = 0.5f;
    direct.setDirect(0);
    bad += direct.from != -1 || direct.under(acts) || direct.lastAction != 0 || !near(direct.lastTime, 0.0f) ||
           direct.changed || !near(direct.lag(), 0.0f);
    direct.begin(1, 0.0f, acts);
    bad += direct.from != 0 || direct.lastAction != 1 || !near(direct.weight(), 0.5f) || direct.under(acts) != &acts[0];
    // Returning after a one-shot must hold the outgoing terminal frame: do not fmod 34 + 1 back to 0.
    std::vector<cr::Action> returnActions = acts;
    returnActions[0].duration = 35.0f;
    cr::MotionBlend returning;
    returning.lastAction = 0;
    returning.begin(1, 35.0f, returnActions);
    returning.holdFromAtEnd(returnActions);
    bad += !returning.holdFromEnd || !near(returning.fromTime, 34.0f);
    float returningTime = 0.0f;
    bad += !returning.step(1, returningTime, 1.0f, returnActions) || !near(returning.fromTime, 34.0f) ||
           !returning.holdFromEnd;
    // Return -> idle after the backward hop: hold the last crouched return frame
    // through the get-up cross-fade, rather than wrapping the outgoing return to frame 0.
    std::vector<cr::Action> getUpActions = acts;
    getUpActions[0].duration = 18.0f;
    cr::MotionBlend getUp;
    getUp.lastAction = 0;
    getUp.begin(1, 18.0f, getUpActions);
    getUp.holdFromAtEnd(getUpActions);
    float idleTime = 0.0f;
    bad += !getUp.step(1, idleTime, 1.0f, getUpActions) || !near(getUp.fromTime, 17.0f) || !getUp.holdFromEnd;
    cr::MotionBlend wrapping;
    wrapping.lastAction = 0;
    wrapping.begin(1, 34.0f, returnActions);
    wrapping.step(1, returningTime, 1.0f, returnActions);
    bad += !near(wrapping.fromTime, 0.0f); // normal looping cross-fades retain their wrap behavior

    // Looping fixture used for both outgoing-blend and track-sampling assertions.
    cr::Action loop;
    loop.duration = 5;
    loop.segments.resize(1);
    cr::Track move;
    move.type = 1, move.comps = 3;
    for (float f : {0.0f, 5.0f}) {
        cr::Key k;
        k.time = f, k.mode = 1, k.n = 1;
        k.v[0] = f;
        move.keys.push_back(k);
    }
    loop.segments[0].push_back(move);
    // A looping outgoing action keeps its authored loop range during a two-frame cross-fade.
    cr::MotionBlend loopBlend;
    loopBlend.lastAction = 0;
    loopBlend.lastTime = 3.5f;
    float loopBlendTime = 0.0f;
    loopBlend.begin(1, 3.5f, returnActions, 1.0f, 4.0f);
    bad += !near(loopBlend.fromLoopStart, 1.0f) || !near(loopBlend.fromLoopEnd, 4.0f);
    bad += !loopBlend.step(1, loopBlendTime, 1.0f, returnActions) || !near(loopBlend.fromTime, 1.5f);
    bad += !near(cr::interpolateLoopedTime(3.5f, 1.5f, 0.5f, 1.0f, 4.0f), 1.0f);
    bad += !near(cr::interpolateLoopedTime(3.5f, 1.5f, 0.25f, 1.0f, 4.0f), 3.75f);
    cr::computeBlendedLocalPoses(sk, &loop, 4.5f, &loop, 0.0f, 0.5f, p, 1.0f, 4.0f, -1.0f, -1.0f);
    bad += !near(p[0].t[0], 0.75f); // source track evaluates 4.5 as loop frame 1.5

    // j010.bin built-in action 9, segment/node 52, authored frames 4 and 5.
    // The file changes Euler branch: endpoint orientations differ by only ~7.1 degrees,
    // but component-wise interpolation takes a near-180-degree detour without branch selection.
    cr::Action j010Action;
    j010Action.duration = 35.0f;
    j010Action.segments.resize(1);
    cr::Track j010Rotation;
    j010Rotation.type = 5, j010Rotation.comps = 3;
    cr::Key j010Frame4, j010Frame5;
    j010Frame4.time = 4.0f, j010Frame4.mode = 1, j010Frame4.n = 1;
    j010Frame4.v[0] = 0.0f, j010Frame4.v[1] = 0.0f, j010Frame4.v[2] = -0.0505434126f;
    j010Frame5.time = 5.0f, j010Frame5.mode = 1, j010Frame5.n = 1;
    j010Frame5.v[0] = -0.5f, j010Frame5.v[1] = 0.5f, j010Frame5.v[2] = 0.4298067093f;
    j010Rotation.keys = {j010Frame4, j010Frame5};
    j010Action.segments[0].push_back(j010Rotation);
    cr::NodePose j010Start, j010Middle, j010End;
    cr::computeLocalPoses(sk, &j010Action, 4.0f, p); j010Start = p[0];
    cr::computeLocalPoses(sk, &j010Action, 4.5f, p); j010Middle = p[0];
    cr::computeLocalPoses(sk, &j010Action, 5.0f, p); j010End = p[0];
    bad += rotationDistanceDegrees(j010Start, j010End) > 8.0f;
    bad += rotationDistanceDegrees(j010Start, j010Middle) > 4.0f ||
           rotationDistanceDegrees(j010Middle, j010End) > 4.0f;
    float j010LoopSample[4] = {};
    bad += !cr::evaluateTrackLooped(j010Rotation, 4.5f, 0.0f, 6.0f, j010LoopSample) ||
           !near(j010LoopSample[0], 0.0f) || !near(j010LoopSample[1], 0.0f) ||
           !near(j010LoopSample[2], -0.06036835f);
    // the step sequence: change -> one frame blended (time held at 0), one frame of the new at 0, then on
    cr::MotionBlend mb;
    float time = 3;
    bad += mb.step(0, time, 1, acts) || mb.under(acts) || mb.lag() != 0; // the first action: no blend
    time = 4;
    bad += mb.step(0, time, 1, acts);                   // runs
    time = 0;                                           // (a change: the caller resets the time)
    bad += !mb.step(1, time, 1, acts) || mb.under(acts) != &acts[0] || !near(mb.fromTime, 4) || !near(mb.weight(), 0.5f);
    bad += !mb.step(1, time, 1, acts) || mb.under(acts) || time != 0; // the new alone, still at its first frame
    bad += mb.step(1, time, 1, acts) || !near(mb.lag(), 2);          // then it runs (the caller advances it)
    // An action change detected by step() itself must clear the return-only hold mode.
    cr::MotionBlend autoSwitch;
    autoSwitch.lastAction = 0;
    autoSwitch.holdFromEnd = true;
    autoSwitch.fromLoopStart = 1.0f;
    autoSwitch.fromLoopEnd = 4.0f;
    float autoSwitchTime = 5.0f;
    bad += !autoSwitch.step(1, autoSwitchTime, 0.0f, returnActions) || autoSwitch.holdFromEnd ||
           !near(autoSwitch.fromLoopStart, -1.0f) || !near(autoSwitch.fromLoopEnd, -1.0f);
    // sub-frame updates: blended for the first frame's length only
    cr::MotionBlend fine;
    time = 0;
    fine.step(0, time, 0.25f, acts);
    fine.step(1, time, 0.25f, acts);
    int blended = 0, heldUpdates = 0;
    for (int i = 0; i < 12; ++i) {
        if (fine.under(acts)) ++blended;
        if (fine.step(1, time, 0.25f, acts)) ++heldUpdates;
    }
    bad += blended != 4 || heldUpdates != 7;
    // c111: 13 segments for 12 nodes, the last empty - segment i on node i
    cr::Skeleton s12;
    s12.nodes.resize(12);
    cr::Action spin = action(0, 0.5f, 13);
    spin.segments[3] = spin.segments[0], spin.segments[0].clear();
    bad += !cr::emptyTail(s12, spin);
    cr::computeLocalPoses(s12, &spin, 5, p);
    bad += !near(std::fabs(zTurn(p[3])), 0.5f) || !near(zTurn(p[0]), 0); // node 3 turned, node 0 at rest
    cr::Action keyedTail = spin;
    keyedTail.segments[12] = keyedTail.segments[3];
    bad += cr::emptyTail(s12, keyedTail);

    // The looping fixture above also exercises wrapped pose evaluation.
    float sample[4] = {};
    bad += !cr::evaluateTrackLooped(move, 3.5f, 1.0f, 4.0f, sample) || !near(sample[0], 2.0f);
    bad += !cr::evaluateTrackLooped(move, 4.0f, 1.0f, 4.0f, sample) || !near(sample[0], 1.0f);
    bad += !cr::evaluateTrackLooped(move, 4.5f, 1.0f, 4.0f, sample) || !near(sample[0], 1.5f);
    cr::computeLocalPoses(sk, &loop, 3.5f, p, 1.0f, 4.0f);
    bad += !near(p[0].t[0], 2.0f);
    cr::computeLocalPoses(sk, &loop, 4.5f, p, 1.0f, 4.0f);
    bad += !near(p[0].t[0], 1.5f);
    // During a change, the incoming action's loop range is applied independently of the old pose.
    cr::computeBlendedLocalPoses(sk, &loop, 3.5f, &loop, 4.5f, 0.5f, p, -1.0f, -1.0f, 1.0f, 4.0f);
    bad += !near(p[0].t[0], 2.5f);
    float frameA[4] = {}, frameB[4] = {}, frameFrac = 0.0f;
    const int sampled = cr::sampleTrackFrames(move, 3.5f, 1.0f, 4.0f, frameA, frameB, frameFrac);
    bad += sampled != 2 || !near(frameA[0], 3.0f) || !near(frameB[0], 1.0f) || !near(frameFrac, 0.5f);

    // j010 action 9, node 52: the source keys switch to an equivalent Euler branch.
    // Quaternion interpolation must take the short orientation path between frames 4 and 5.
    cr::Action j010Action;
    j010Action.duration = 35.0f;
    j010Action.segments.resize(1);
    cr::Track j010Rotation;
    j010Rotation.type = 5, j010Rotation.comps = 3;
    cr::Key j010Frame4, j010Frame5;
    j010Frame4.time = 4.0f, j010Frame4.mode = 1, j010Frame4.n = 1;
    j010Frame4.v[0] = 0.0f, j010Frame4.v[1] = 0.0f, j010Frame4.v[2] = -0.0505434126f;
    j010Frame5.time = 5.0f, j010Frame5.mode = 1, j010Frame5.n = 1;
    j010Frame5.v[0] = -0.5f, j010Frame5.v[1] = 0.5f, j010Frame5.v[2] = 0.4298067093f;
    j010Rotation.keys = {j010Frame4, j010Frame5};
    j010Action.segments[0].push_back(j010Rotation);
    cr::NodePose j010Start, j010Middle, j010End;
    cr::computeLocalPoses(sk, &j010Action, 4.0f, p); j010Start = p[0];
    cr::computeLocalPoses(sk, &j010Action, 4.5f, p); j010Middle = p[0];
    cr::computeLocalPoses(sk, &j010Action, 5.0f, p); j010End = p[0];
    bad += rotationDistanceDegrees(j010Start, j010End) > 8.0f;
    bad += rotationDistanceDegrees(j010Start, j010Middle) > 4.0f ||
           rotationDistanceDegrees(j010Middle, j010End) > 4.0f;

    // A skinned mesh without a Figure attachment uses model-root space (identity), not a rigid pose.
    cr::Skeleton rootSkin;
    rootSkin.nodes.resize(2);
    rootSkin.nodes[1].parent = 0;
    rootSkin.nodes[1].translation[0] = 1.0f;
    rootSkin.restWorld.resize(2);
    rootSkin.restWorld[1].m[12] = 1.0f;
    rootSkin.restWorldInverse.resize(2);
    rootSkin.restWorldInverse[1].m[12] = -1.0f;
    cr::Action boneMove;
    boneMove.duration = 3;
    boneMove.segments.resize(2);
    cr::Track boneTranslation;
    boneTranslation.type = 1, boneTranslation.comps = 3;
    for (float f : {0.0f, 2.0f}) {
        cr::Key key;
        key.time = f, key.mode = 1, key.n = 1;
        key.v[0] = f + 1.0f;
        boneTranslation.keys.push_back(key);
    }
    boneMove.segments[1].push_back(boneTranslation);
    cr::Mesh rootSkinnedMesh;
    rootSkinnedMesh.skinned = true;
    rootSkinnedMesh.posOf = {0};
    rootSkinnedMesh.bindPositions = {0, 0, 0};
    rootSkinnedMesh.boneNodes = {1};
    rootSkinnedMesh.influenceCount = {1};
    rootSkinnedMesh.influenceBone = {0, 0, 0, 0};
    rootSkinnedMesh.influenceWeight = {1, 0, 0, 0};
    cr::Model rootSkinModel;
    rootSkinModel.skeleton = rootSkin;
    std::vector<cr::Mat4> rootWorld;
    std::vector<float> rootPose;
    cr::computeWorld(rootSkin, &boneMove, 0.0f, rootWorld);
    cr::skinMesh(rootSkinModel, rootSkinnedMesh, rootWorld, rootPose);
    bad += rootPose.size() != 3 || !near(rootPose[0], 0.0f);
    cr::computeWorld(rootSkin, &boneMove, 2.0f, rootWorld);
    cr::skinMesh(rootSkinModel, rootSkinnedMesh, rootWorld, rootPose);
    bad += rootPose.size() != 3 || !near(rootPose[0], 2.0f);
    cr::Mesh malformedIndex = rootSkinnedMesh;
    malformedIndex.posOf = {99};
    cr::skinMesh(rootSkinModel, malformedIndex, rootWorld, rootPose);
    bad += rootPose.size() != 3 || !near(rootPose[0], 0.0f) || !near(rootPose[1], 0.0f) || !near(rootPose[2], 0.0f);

    std::printf("pose blend: weighted sum, quaternion sample interpolation, loop boundary, root skinning and bad-index guard; %d problems\n", bad);
    return bad ? 1 : 0;
}
