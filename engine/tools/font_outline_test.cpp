#include "gfx/font_outline.hpp"

#include <cstdint>
#include <iostream>

namespace {

uint8_t alphaAt(const cr::Image& image, int x, int y) {
    return image.rgba[(size_t(y) * size_t(image.width) + size_t(x)) * 4 + 3];
}

bool fail(const char* message) {
    std::cerr << message << '\n';
    return false;
}

} // namespace

int main() {
    cr::Image glyph;
    glyph.width = glyph.height = 7;
    glyph.rgba.assign(7u * 7u * 4u, 0);
    const size_t solid = (3u * 7u + 3u) * 4u;
    glyph.rgba[solid] = glyph.rgba[solid + 1] = glyph.rgba[solid + 2] = 255;
    glyph.rgba[solid + 3] = 255;
    const size_t antialias = (3u * 7u + 4u) * 4u;
    glyph.rgba[antialias] = glyph.rgba[antialias + 1] = glyph.rgba[antialias + 2] = 255;
    glyph.rgba[antialias + 3] = 128;

    cr::Image edge;
    if (!cr::makeGlyphOutline(glyph, 2, edge)) return fail("outline generation failed") ? 0 : 1;
    if (edge.width != glyph.width || edge.height != glyph.height) return fail("outline dimensions changed") ? 0 : 1;
    if (alphaAt(edge, 3, 3) != 0) return fail("outline filled the glyph interior") ? 0 : 1;
    if (alphaAt(edge, 4, 3) != 127) return fail("antialiased edge coverage was not preserved") ? 0 : 1;
    if (alphaAt(edge, 5, 3) != 255) return fail("outline did not reach the requested radius") ? 0 : 1;
    if (alphaAt(edge, 5, 5) != 0) return fail("outline exceeded its circular radius") ? 0 : 1;
    // The antialiased source pixel at (4, 3) is exactly two pixels from (6, 3),
    // so its 128 coverage must extend to that radius; the diagonal is outside it.
    if (alphaAt(edge, 6, 3) != 128) return fail("antialiased coverage did not reach the outline radius") ? 0 : 1;
    if (alphaAt(edge, 6, 5) != 0) return fail("outline extended beyond its circular radius") ? 0 : 1;

    // Compare the optimized sliding-window implementation with the original circular
    // neighbourhood definition over multiple dimensions, radii, and antialiased inputs.
    for (int h = 1; h <= 11; ++h) {
        for (int w = 1; w <= 13; ++w) {
            for (int radius = 1; radius <= 5; ++radius) {
                cr::Image sample;
                sample.width = w;
                sample.height = h;
                sample.rgba.assign(size_t(w) * size_t(h) * 4u, 0);
                uint32_t state = uint32_t(w * 7919 + h * 104729 + radius * 65537);
                for (size_t i = 0; i < size_t(w) * size_t(h); ++i) {
                    state = state * 1664525u + 1013904223u;
                    const uint8_t alpha = uint8_t(state >> 24);
                    sample.rgba[i * 4u] = sample.rgba[i * 4u + 1u] = sample.rgba[i * 4u + 2u] = 255;
                    sample.rgba[i * 4u + 3u] = alpha;
                }
                cr::Image actual;
                if (!cr::makeGlyphOutline(sample, radius, actual))
                    return fail("optimized outline generation failed") ? 0 : 1;
                const int r2 = radius * radius;
                for (int y = 0; y < h; ++y) {
                    for (int x = 0; x < w; ++x) {
                        const size_t at = (size_t(y) * size_t(w) + size_t(x)) * 4u;
                        const uint8_t face = sample.rgba[at + 3u];
                        uint8_t maximum = face;
                        for (int dy = -radius; dy <= radius; ++dy) {
                            for (int dx = -radius; dx <= radius; ++dx) {
                                if (dx * dx + dy * dy > r2) continue;
                                const int xx = x + dx, yy = y + dy;
                                if (xx < 0 || xx >= w || yy < 0 || yy >= h) continue;
                                const size_t source = (size_t(yy) * size_t(w) + size_t(xx)) * 4u + 3u;
                                maximum = std::max(maximum, sample.rgba[source]);
                            }
                        }
                        const uint8_t expected = maximum > face ? uint8_t(maximum - face) : uint8_t(0);
                        if (alphaAt(actual, x, y) != expected)
                            return fail("sliding-window outline differs from circular reference") ? 0 : 1;
                    }
                }
            }
        }
    }

    return 0;
}
