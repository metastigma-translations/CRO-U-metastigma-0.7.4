// The motion cross-fade (mdl_set_act_motion / mdl_actctl_prc / __mceActionSegment_calcBlendTransform)
// and actions with empty segments past the last node (c111's warp crystal)
#include "scene/pose.hpp"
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
    // m101 node_30: built-in 1.1 keys scale but not rotation; built-in 10.1
    // keys the same non-identity rest rotation. The blend must not pull it toward identity.
    {
        // m101 node_30: GLB rest / built-in 10.1 rotation is
        // quaternion (0, 0, 0.0443582051, 0.999015689). Convert it to
        // the engine's Euler-turn track representation.
        const float restTurn = std::atan2(0.0443582051f, 0.999015689f) / 3.14159265359f;
        const float angle = restTurn * 6.28318530718f;
        cr::Skeleton sparse;
        sparse.nodes.resize(1);
        sparse.nodes[0].axes[0][0] = std::cos(angle);
        sparse.nodes[0].axes[0][1] = std::sin(angle);
        sparse.nodes[0].axes[1][0] = -std::sin(angle);
        sparse.nodes[0].axes[1][1] = std::cos(angle);

        cr::Action scaleOnly;
        scaleOnly.duration = 10;
        scaleOnly.segments.resize(1);
        cr::Track scale;
        scale.type = 11, scale.comps = 3;
        for (float f : {0.0f, 10.0f}) {
            cr::Key key;
            key.time = f, key.mode = 1, key.n = 1;
            key.v[0] = key.v[1] = key.v[2] = 1.0f;
            scale.keys.push_back(key);
        }
        scaleOnly.segments[0].push_back(scale);

        cr::Action sameRestRotation;
        sameRestRotation.duration = 10;
        sameRestRotation.segments.resize(1);
        cr::Track rotation;
        rotation.type = 5, rotation.comps = 3;
        for (float f : {0.0f, 10.0f}) {
            cr::Key key;
            key.time = f, key.mode = 1, key.n = 1;
            key.v[2] = restTurn;
            rotation.keys.push_back(key);
        }
        sameRestRotation.segments[0].push_back(rotation);

        cr::computeBlendedLocalPoses(sparse, &scaleOnly, 0, &sameRestRotation, 0, 0.5f, p);
        bad += !near(zTurn(p[0]), restTurn);
    }
    // A battle slot can change after the actor's time has advanced this tick. The blend
    // must use that outgoing pose, not MotionBlend::lastTime from before the tick.
    cr::MotionBlend switched;
    switched.lastAction = 0;
    switched.lastTime = 3.0f;
    switched.begin(1, 4.0f, acts);
    bad += switched.from != 0 || !near(switched.fromTime, 4.0f) || switched.lastAction != 1;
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

    // A looping track's last partial frame interpolates back toward loopStart,
    // never into the action's non-looping tail (the battle wing / weapon snap).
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

    std::printf("pose blend: weighted sum, slerp, sub-frame changes, loop boundary, empty tail; %d problems\n", bad);
    return bad ? 1 : 0;
}
