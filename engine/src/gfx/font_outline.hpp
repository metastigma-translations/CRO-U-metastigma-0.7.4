#pragma once

// Builds a one-pass glyph outline from a rasterised white-on-transparent font image.
// The caller draws this texture once underneath the original glyph; unlike eight offset
// draw calls, overlapping outline pixels are combined before blending.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "assets/texture.hpp"

namespace cr {

// Grayscale dilation by a circular structuring element. Decompose the integer disk into
// (2r+1) nested-height rectangles: for each horizontal radius dx, the matching vertical
// radius is floor(sqrt(r*r - dx*dx)). Each rectangle is a pair of 1D sliding-maximum
// filters, so the exact circular result costs O(radius * pixels), not O(radius^2 * pixels).
inline bool makeGlyphOutline(const Image& glyph, int radius, Image& out) {
    if (glyph.width <= 0 || glyph.height <= 0 || radius <= 0 || radius > 64) return false;
    const size_t pixelCount = size_t(glyph.width) * size_t(glyph.height);
    const size_t bytes = pixelCount * 4u;
    if (glyph.rgba.size() < bytes) return false;

    out = {};
    out.width = glyph.width;
    out.height = glyph.height;
    out.rgba.assign(bytes, 0);

    std::vector<uint8_t> horizontal(pixelCount, 0);
    std::vector<uint8_t> expanded(pixelCount, 0);
    std::vector<int> queue(size_t(std::max(glyph.width, glyph.height)));
    const int radiusSquared = radius * radius;
    int verticalRadius = radius;

    // The union of these rectangles is exactly the integer-pixel disk. Using a monotonically
    // decreasing vertical radius avoids floating-point rounding at the circle boundary.
    for (int dx = 0; dx <= radius; ++dx) {
        while (dx * dx + verticalRadius * verticalRadius > radiusSquared) --verticalRadius;

        // Horizontal maximum, one scanline at a time (monotonic deque).
        for (int y = 0; y < glyph.height; ++y) {
            int head = 0, tail = 0, next = 0;
            const size_t row = size_t(y) * size_t(glyph.width);
            for (int x = 0; x < glyph.width; ++x) {
                const int right = std::min(glyph.width - 1, x + dx);
                while (next <= right) {
                    const uint8_t value = glyph.rgba[(row + size_t(next)) * 4u + 3u];
                    while (tail > head) {
                        const int previous = queue[size_t(tail - 1)];
                        const uint8_t previousValue = glyph.rgba[(row + size_t(previous)) * 4u + 3u];
                        if (previousValue > value) break;
                        --tail;
                    }
                    queue[size_t(tail++)] = next++;
                }
                while (head < tail && queue[size_t(head)] < x - dx) ++head;
                horizontal[row + size_t(x)] =
                    glyph.rgba[(row + size_t(queue[size_t(head)])) * 4u + 3u];
            }
        }

        // Vertical maximum of the horizontally dilated rows, merged into the disk maximum.
        for (int x = 0; x < glyph.width; ++x) {
            int head = 0, tail = 0, next = 0;
            for (int y = 0; y < glyph.height; ++y) {
                const int bottom = std::min(glyph.height - 1, y + verticalRadius);
                while (next <= bottom) {
                    const uint8_t value = horizontal[size_t(next) * size_t(glyph.width) + size_t(x)];
                    while (tail > head) {
                        const int previous = queue[size_t(tail - 1)];
                        const uint8_t previousValue =
                            horizontal[size_t(previous) * size_t(glyph.width) + size_t(x)];
                        if (previousValue > value) break;
                        --tail;
                    }
                    queue[size_t(tail++)] = next++;
                }
                while (head < tail && queue[size_t(head)] < y - verticalRadius) ++head;
                const size_t at = size_t(y) * size_t(glyph.width) + size_t(x);
                expanded[at] = std::max(expanded[at],
                    horizontal[size_t(queue[size_t(head)]) * size_t(glyph.width) + size_t(x)]);
            }
        }
    }

    for (size_t i = 0; i < pixelCount; ++i) {
        const uint8_t face = glyph.rgba[i * 4u + 3u];
        const uint8_t coverage = std::max(face, expanded[i]);
        // The outline is drawn beneath the face. Normalise by the face's remaining transparency
        // so their alpha composite reproduces the dilated coverage instead of leaving a halo.
        const unsigned remaining = 255u - unsigned(face);
        const uint8_t edge = coverage > face
            ? uint8_t((unsigned(coverage - face) * 255u + remaining / 2u) / remaining)
            : uint8_t(0);
        out.rgba[i * 4u] = out.rgba[i * 4u + 1u] = out.rgba[i * 4u + 2u] = 255;
        out.rgba[i * 4u + 3u] = edge;
    }
    return true;
}

} // namespace cr
