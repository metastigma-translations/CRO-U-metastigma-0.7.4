# Field character texture minification

Status: code change prepared for testing. The shimmer reduction still needs visual confirmation in the game.

## Findings from f009a / f009b

- The packages contain a single 256x256 Vita GXT texture level; the source files do not contain a mip chain.
- The embedded alpha channel is binary: every pixel is either 0 or 255.
- The materials use nearest source filtering, repeat addressing and positive alpha-test references 25 and 255.
- Their appearance records use identity UV transforms. The package animation tables do not bind to those appearance reference IDs, so the inspected package does not provide a material UV-scroll explanation for this character.
- In the port, decoded model-package GXT textures previously kept `Image::mipmaps == false`, while HD replacement textures get mipmaps in `applyHd()`.

## Change

The GXT model-package path now applies the same treatment already used for HD replacements:

- Enable mipmap generation for model-package GXT textures.
- For binary alpha (only 0/255 values, with at least one transparent pixel), mark the texture as a cut-out and fill RGB values beneath transparent pixels using the existing `fillSeeThrough()` helper.
- Keep the decoded base alpha values unchanged. The existing renderer's cut-out path raises the alpha reference to 0.5 and disables ordinary alpha blending for the relevant standard alpha-blended material. This avoids treating partially covered mip texels as ordinary blended fringes.
- GXT screen-art decoding outside model packages is not changed. MCT textures are not changed.

The GPU backends already support mip generation for `Image::mipmaps`; this patch uses those existing GL and Vulkan paths instead of adding a second mip-chain format or a new sampler implementation.

## Validation

A new `gxt-texture` CTest checks that binary transparent model GXT receives mipmaps and cut-out treatment, opaque and fractional-alpha textures retain their normal alpha semantics, and the original base alpha plane is unchanged.

Manual visual validation is still required:
1. Windows / Vulkan, with Smooth Filter both off and on.
2. Windows / OpenGL, with Smooth Filter both off and on.
3. Android / GLES, checking both standing and walking.
4. Confirm other model-package effects remain visually correct.

This PR is an experiment against minification shimmer, not proof that every field-texture artifact has the same cause. Do not merge solely on the decoder test.
