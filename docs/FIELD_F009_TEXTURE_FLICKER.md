# Field Player Model Flicker: f009a / f009b

**Status:** Fix visually verified in-game.
**Base:** `main` at the time the branch was created — `fdd992708916c8e2fcad7d9b4cea23de5121d221`.
**Code changed:** `engine/src/app/field_puzzle.cpp`.

## Goal

Investigate flickering on the field player model surfaces (`f009a.bin` / `f009b.bin`) by examining the actual differences between field and battle rendering. Do not modify texture data, alpha-test settings, blend factors, or normal material sorting without evidence that such changes are necessary.

## Established Findings

- A comparison of `f009a.bin` with `j009a.bin`, and `f009b.bin` with `j009b.bin`, shows that the model's MCM block and the corresponding texture MCT/GXT block are byte-identical. The external animation package table is different.
- The examined `f009a/b` models contain four material groups. Two use an alpha-test threshold of 25 and opaque rendering; the other two use an alpha-test threshold of 255 and blend factors 4/5. The base diffuse colors are white.
- The field loads the leader through `placePlayer()` and applies `mdlMemRules()`, which only sets `unlit = 1` on materials. Battle actors are loaded separately.
- `drawLoaded()` sorts opaque materials before blended ones; the field draw queue, `drawFigureQueue()`, also groups draw calls by `queueKey`. The overall ordering principle is the same for materials belonging to a single character.
- During the field pass, props are first written to the depth buffer with color writes disabled. The leader and NPCs are drawn afterward.
- Before this change, only the field leader received `setDepthAnchor()`. In both the GL and Vulkan vertex shaders, every vertex behind the anchor had its clip-space Z replaced with the same NDC depth. This collapses the relative depth of those vertices even though their X/Y coordinates and skinned positions continue to change. As a result, overlapping surfaces within the model can depth-fight.
- The current upstream repository, `metastigma/CRO-U-metastigma`, does not contain this depth-anchor path. Field props still go through the depth-only pass, after which the player is rendered without having its depth overridden.
- Upstream commit `402bdf9` introduced the depth anchor and described a separate visual effect: a limb being clipped at the edge of a bed. That description must not be conflated with the separate bed-collision bug reported by the user, where the character could enter the bed geometry. The collision bug was fixed before the fork and is unrelated to the current flicker investigation. This branch makes no collision changes.

## Change in This Branch

Remove the anchor-height constant and the `setDepthAnchor()/clearDepthAnchor()` calls from leader rendering in `drawFigureQueue()`.

Preserved:
- The field-props depth-only pass.
- The regular material depth-test and depth-write states.
- The current `queueKey` ordering for the player and NPCs.
- Skinning, UV updates, and material-specific alpha/blend parameters.

This change does not modify textures or collision handling, and does not add mipmaps.

## Related Previous Changes

- The depth anchor was introduced in upstream commit `402bdf9` and carried into the fork.
- PR #23, which was closed without being merged, disabled the anchor only when depth occluders were not being rendered. On a normal map with props loaded, the anchor remained enabled, so that approach did not test behavior on a regular map containing occluder geometry.
- This change tests the hypothesis that forcing Z to a single value collapses depth within the skinned model itself.
- The old bed-collision bug had already been fixed before the fork. It is not the cause of the current flicker, is not touched by this PR, and is not part of its validation criteria.

## Validation

**Verified in-game:** the field player no longer exhibits the depth-related surface flicker addressed by this change.

The fix was checked visually in the game. This records runtime verification; it does not claim additional CI results or platform-specific test coverage.

## Current Change Status

- The code change is in `engine/src/app/field_puzzle.cpp`.
- The investigation and its rendering rationale are documented here.
- The bed-collision bug is explicitly outside the scope of this investigation.
- The visual fix has been verified in-game.
