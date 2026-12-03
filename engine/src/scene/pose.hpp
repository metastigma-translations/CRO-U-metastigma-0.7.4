#pragma once
// Skeleton posing and CPU skinning (see docs/FORMATS.md: TransformTree, Skinning).

#include <vector>

#include "assets/animation.hpp"
#include "assets/model.hpp"
#include "core/math.hpp"

namespace cr {

// A node's local transform as computeWorld composes it (local = T * R * S): its rotation's basis
// columns (unscaled), translation and scale
struct NodePose {
    float cols[3][3];
    float t[3];
    float s[3];
};
// Every node's local transform for `action` at `time` (frames); a null action gives the rest pose
void computeLocalPoses(const Skeleton& skel, const Action* action, float time, std::vector<NodePose>& out,
                       float loopStart = -1.0f, float loopEnd = -1.0f);

// _mdl_set_act_motion's explicit cross-fade: when requested, both actions run for kFrames (2 at every
// call site) with the new one weighted k / kFrames: one frame half and half - the old motion running
// on, the new held at its first frame - then one of the new alone at its first frame; then it runs.
struct MotionBlend {
    static constexpr float kFrames = 2;
    int lastAction = -1;
    float lastTime = 0;
    int from = -1;          // the old action while it blends, else -1
    float fromTime = 0;     // its frame
    float since = kFrames;  // frames since the last change (length: none in progress)
    float length = kFrames; // the change's frames (a script's Anim2 names its own)
    float holdTime = 0;     // the frame the new action holds through the change (Anim2's start frame)
    bool changed = false;   // the current action came in through a change (and lags it)
    bool holdFromEnd = false; // keep a one-shot's terminal outgoing pose during a return blend
    float fromLoopStart = -1.0f, fromLoopEnd = -1.0f; // outgoing action's effective loop range
    // Once per update, before `time` advances by `frames`: notes a change of `action` (its time reset to
    // 0), runs the old motion on, holds `time` at 0 through the change. True while held (don't advance).
    bool step(int action, float& time, float frames, const std::vector<Action>& actions);
    // A caller that switches actions between simulation ticks supplies the outgoing pose time
    // directly; lastTime is sampled before the tick's time advance and can be one frame stale.
    void begin(int action, float outgoingTime, const std::vector<Action>& actions,
               float outgoingLoopStart = -1.0f, float outgoingLoopEnd = -1.0f) {
        const bool blend = lastAction >= 0 && lastAction < int(actions.size()) &&
                           action >= 0 && action < int(actions.size()) && action != lastAction;
        from = blend ? lastAction : -1, fromTime = outgoingTime, since = blend ? 0 : kFrames;
        length = kFrames, holdTime = 0, changed = blend, holdFromEnd = false;
        fromLoopStart = blend ? outgoingLoopStart : -1.0f;
        fromLoopEnd = blend ? outgoingLoopEnd : -1.0f;
        lastAction = action, lastTime = 0;
    }
    // Native direct next-action setter: discard any under-motion but retain the new current action
    // so a subsequent explicit change can still blend from it.
    void setDirect(int action) {
        lastAction = action, lastTime = 0;
        from = -1, fromTime = 0, since = length = kFrames;
        holdTime = 0, changed = false, holdFromEnd = false;
        fromLoopStart = fromLoopEnd = -1.0f;
    }
    // A change made on purpose (mdl_set_act_motion_loop_frm): `action` from frame `start`, the one
    // before blended under it over `frames` (0: a cut), the same action started over too
    void restart(int action, float start, float frames, const std::vector<Action>& actions) {
        const bool blend = frames > 0 && lastAction >= 0 && lastAction < int(actions.size()) && action >= 0 && action < int(actions.size());
        from = blend ? lastAction : -1, fromTime = lastTime, changed = blend;
        length = blend ? frames : kFrames, holdTime = blend ? start : 0, since = blend ? 0 : length;
        lastAction = action, lastTime = start, holdFromEnd = false;
        fromLoopStart = fromLoopEnd = -1.0f;
    }
    // The old action to blend under the current one now (the change's frames but the last), else null
    const Action* under(const std::vector<Action>& actions) const {
        return from >= 0 && from < int(actions.size()) && since < length - 1 ? &actions[size_t(from)] : nullptr;
    }
    float weight() const { return std::min(1.0f, (since + 1) / length); } // the new action's, while under() is set
    float lag() const { return !changed ? 0 : since < length ? since : length; } // frames its clock lags the change
    // Hold the outgoing one-shot on its final authored frame while a return slot blends in.
    void holdFromAtEnd(const std::vector<Action>& actions) {
        if (from < 0 || from >= int(actions.size())) return;
        const float d = actions[size_t(from)].duration;
        if (d > 0) fromTime = std::min(fromTime, std::max(d - 1.0f, 0.0f));
        holdFromEnd = true;
        fromLoopStart = fromLoopEnd = -1.0f;
    }
    void reset() { *this = MotionBlend(); }
};

// Interpolate adjacent samples of a looping animation across its loop boundary.
float interpolateLoopedTime(float from, float to, float alpha, float loopStart, float loopEnd);

// Local poses / world matrices for `from` at `fromTime` and `to` at `toTime` blended with `to` weighted
// `toWeight` (__mceActionSegment_calcBlendTransform)
void computeBlendedLocalPoses(const Skeleton& skel, const Action* from, float fromTime, const Action* to, float toTime,
                              float toWeight, std::vector<NodePose>& out, float fromLoopStart = -1.0f, float fromLoopEnd = -1.0f,
                              float toLoopStart = -1.0f, float toLoopEnd = -1.0f);
void computeBlendedWorld(const Skeleton& skel, const Action* from, float fromTime, const Action* to, float toTime, float toWeight,
                         std::vector<Mat4>& world, float fromLoopStart = -1.0f, float fromLoopEnd = -1.0f,
                         float toLoopStart = -1.0f, float toLoopEnd = -1.0f);

// World matrices of every skeleton node for `action` at `time` (frames).
// A null action gives the rest pose; an action animates its first segments' nodes.
void computeWorld(const Skeleton& skel, const Action* action, float time, std::vector<Mat4>& world,
                  float loopStart = -1.0f, float loopEnd = -1.0f);

// True if `action` has more segments than the skeleton has nodes and those past the last node are empty.
bool emptyTail(const Skeleton& skel, const Action& action);
// True if `action` animates this skeleton (one segment per node).
bool actionFits(const Skeleton& skel, const Action& action);
// One to six segments short of it: a package's motions that leave a model's last nodes at rest
// (Escher's gene casts 56 of 58, m103's staged attack 148 of 149; Omega's m222a..c / c222a 136 of
// 142 - m222b, group 725's, has no .mca of its own). Motions with more segments
// than nodes stay out unless the extra ones are empty (emptyTail; segment i is node i).
bool actionNearlyFits(const Skeleton& skel, const Action& action);

// Deforms `mesh` into world space using node world matrices `world`.
// Writes xyz per render vertex into `out`.
void skinMesh(const Model& model, const Mesh& mesh, const std::vector<Mat4>& world, std::vector<float>& out);

} // namespace cr
