// Focused tests for the binary-alpha filtering preparation used by Vita GXT model textures.
#include "assets/gxt.hpp"

#include <cstdio>
#include <cstdint>
#include <vector>

int main() {
    int failures = 0;
    auto check = [&](bool ok, const char* message) {
        if (!ok) {
            ++failures;
            std::fprintf(stderr, "GXT texture FAILED: %s\n", message);
        }
    };

    // A one-dimensional transparent edge: RGB under the transparent texel is filled from
    // the neighbouring opaque texel, while the original alpha plane remains untouched.
    cr::Image cutout;
    cutout.width = 2;
    cutout.height = 1;
    cutout.rgba = {200, 30, 40, 255, 0, 0, 0, 0};
    const std::vector<uint8_t> originalAlpha = {cutout.rgba[3], cutout.rgba[7]};
    cr::prepareGxtModelTexture(cutout);
    check(cutout.mipmaps, "binary-alpha GXT enables mipmaps");
    check(cutout.cutout, "binary-alpha texture with transparency is marked as a cutout");
    check(cutout.rgba[3] == originalAlpha[0] && cutout.rgba[7] == originalAlpha[1],
          "base-level alpha values remain unchanged");
    check(cutout.rgba[4] == 200 && cutout.rgba[5] == 30 && cutout.rgba[6] == 40,
          "transparent-edge RGB is filled from the adjacent opaque texel");

    cr::Image opaque;
    opaque.width = opaque.height = 1;
    opaque.rgba = {10, 20, 30, 255};
    cr::prepareGxtModelTexture(opaque);
    check(opaque.mipmaps, "opaque GXT texture also enables mipmaps");
    check(!opaque.cutout, "fully opaque texture is not marked as a cutout");

    cr::Image fractional;
    fractional.width = fractional.height = 1;
    fractional.rgba = {10, 20, 30, 128};
    cr::prepareGxtModelTexture(fractional);
    check(!fractional.mipmaps, "fractional-alpha texture keeps its original one-level sampling");
    check(!fractional.cutout, "fractional-alpha texture keeps ordinary alpha blending");

    cr::Image alphaOnly;
    alphaOnly.width = alphaOnly.height = 1;
    alphaOnly.alphaOnly = true;
    alphaOnly.rgba = {0, 0, 0, 0};
    cr::prepareGxtModelTexture(alphaOnly);
    check(!alphaOnly.mipmaps && !alphaOnly.cutout, "alpha-only images are left untouched");

    return failures ? 1 : 0;
}
