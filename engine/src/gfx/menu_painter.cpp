#include "gfx/menu_painter.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include <SDL3/SDL_log.h>

#include "core/text.hpp"
#include "game/stage_tables.hpp"
#include "gfx/font.hpp"
#include "gfx/font_outline.hpp"
#include "assets/texture.hpp"
#include "assets/hd_texture.hpp"

namespace cr {

namespace {
constexpr float kScale = 2.0f; // menu units -> 1024x768 screen

// Separate icon atlases cut from window_hd.png. Coordinates here are full-resolution
// source pixels; sheetPiece() receives the menu table's half-scale coordinates.
constexpr float kItemsX = 0.0f, kItemsY = 496.0f, kItemsW = 1024.0f, kItemsH = 256.0f;
constexpr float kRoundX = 0.0f, kRoundY = 752.0f, kRoundW = 1024.0f, kRoundH = 128.0f;
constexpr float kItems2X = 512.0f, kItems2Y = 880.0f, kItems2W = 320.0f, kItems2H = 64.0f;
constexpr float kStatusX = 0.0f, kStatusY = 1848.0f, kStatusW = 720.0f, kStatusH = 40.0f;
constexpr float kControlsX = 736.0f, kControlsY = 1984.0f, kControlsCell = 64.0f;
constexpr float kControlsAtlasW = 320.0f, kControlsAtlasH = 64.0f;
constexpr float kFastForwardX = 672.0f, kFastForwardY = 1696.0f;
constexpr float kFieldAtlasW = 560.0f, kFieldAtlasH = 112.0f, kFieldCell = 112.0f;
constexpr float kFieldMapX = 1024.0f, kFieldMapY = 776.0f, kFieldSmallSize = 80.0f;
constexpr float kFieldCampX = 904.0f, kFieldCampY = 1032.0f, kFieldCampSize = 112.0f;
constexpr float kFieldSaveX = 936.0f, kFieldSaveY = 1152.0f;
constexpr float kFieldEncounterOnX = 936.0f, kFieldEncounterOnY = 1240.0f;
constexpr float kFieldEncounterOffX = 936.0f, kFieldEncounterOffY = 1328.0f;
constexpr float kCircleExclamationX = 928.0f, kCircleExclamationY = 392.0f;
constexpr float kCircleExclamationW = 96.0f, kCircleExclamationH = 96.0f;
} // namespace

void MenuPainter::release(Renderer& r) {
    for (auto& [s, c] : text_) {
        // The compute descriptor stored by edgeTex refers to the source glyph image.
        r.destroy(c.edgeTex);
        r.destroy(c.tex);
    }
    text_.clear();
    for (auto& [key, tex] : gradients_) r.destroy(tex);
    gradients_.clear();
    for (Texture& tex : promptButtonTex_) r.destroy(tex);
    for (auto& [name, atlas] : iconAtlases_) r.destroy(atlas.texture);
    iconAtlases_.clear();
    iconAtlasDir_.clear();
    r.destroy(resultDiscTex_);
    resultDiscCorePixels_ = 0;
    for (auto& [key, pair] : imageButtons_)
        for (Texture& tex : pair.states) r.destroy(tex);
    imageButtons_.clear();
    r.destroy(scrollMarkerTex_);
    scrollMarkerCoreW_ = scrollMarkerCoreH_ = 0;
    promptButtonTexCorePixels_.fill(0);
    promptButtonTexXbox_.fill(false);
}


// Called on entering a face-board screen. Successful textures stay cached; only misses are retried.
void MenuPainter::retryMissingFaceBoardAssets() {
    static const char* const names[] = {
        "face_board_0", "face_board_2",
        "face_logo_29", "face_logo_30", "face_logo_31", "face_logo_32"
    };
    for (const char* name : names) {
        const auto it = iconAtlases_.find(name);
        if (it != iconAtlases_.end() && !it->second.texture.id)
            it->second.tried = false;
    }
}

bool MenuPainter::loadIconAtlas(const std::string& name, float expectedAspect, bool mipmapCompressed) {
    if (!r_ || !hdTexturesEnabled_ || hdDirectory_.empty() ||
        name.empty() || expectedAspect <= 0.0f)
        return false;

    std::string dir = hdDirectory_;
    if (dir.back() != '/' && dir.back() != '\\') dir.push_back('/');
    if (dir != iconAtlasDir_) {
        for (auto& [cachedName, atlas] : iconAtlases_) r_->destroy(atlas.texture);
        iconAtlases_.clear();
        iconAtlasDir_ = dir;
    }

    IconAtlas& atlas = iconAtlases_[name];
    if (!atlas.tried) {
        atlas.tried = true; // once until the next face-board screen is opened
        Image image;
        std::string why;
        if (!loadNamedHdImage(dir, name, image, &why, false)) {
            if (why.empty()) why = name + ".dds or " + name + ".png not found";
            SDL_Log("HD icon atlas %s: %s in %s", name.c_str(), why.c_str(), dir.c_str());
            return false;
        }
        const double aspect = image.height > 0 ? double(image.width) / double(image.height) : 0.0;
        if (std::abs(aspect - double(expectedAspect)) > double(expectedAspect) * 0.02) {
            SDL_Log("HD icon atlas %s: expected aspect %.5f, got %dx%d",
                    name.c_str(), double(expectedAspect), image.width, image.height);
            return false;
        }
        // Native BC1/BC3 DDS uploads intentionally keep only their stored base level.
        // These four tiny menu sprites are minified on screen, so expand just them to RGBA
        // and let the backends build a proper mip chain for the actual UI draw size.
        if (mipmapCompressed && image.compression != Image::Compression::None) {
            std::vector<uint8_t> rgba;
            if (!decodeCompressedImage(image, rgba)) {
                SDL_Log("HD icon atlas %s: could not expand BC image for mipmaps", name.c_str());
                return false;
            }
            image.rgba = std::move(rgba);
            image.compressed.clear();
            image.compression = Image::Compression::None;
        }
        image.mipmaps = true;
        atlas.texture = r_->upload(image);
        if (!atlas.texture.id) {
            SDL_Log("HD icon atlas %s: upload failed (%dx%d) in %s",
                    name.c_str(), image.width, image.height, dir.c_str());
        } else {
            SDL_Log("HD icon atlas %s: loaded %dx%d from %s",
                    name.c_str(), atlas.texture.width, atlas.texture.height, dir.c_str());
        }
    }
    return atlas.texture.id != 0;
}

void MenuPainter::sheetPiece(float x, float y, float w, float h, float u, float v,
                             float sourceW, float sourceH, float alpha, float r, float g, float b) {
    if (!r_ || !sheet_ || !sheet_->id || alpha <= 0.001f) return;

    // Menu-table coordinates are half the pixels in window_hd.png.
    const float px = u * kScale, py = v * kScale;
    const float pw = sourceW * kScale, ph = sourceH * kScale;
    const float epsilon = 0.01f;
    float atlasX = 0.0f, atlasY = 0.0f, atlasW = 0.0f, atlasH = 0.0f;

    auto inside = [&](float left, float top, float right, float bottom) {
        return px >= left - epsilon && py >= top - epsilon &&
               px + pw <= right + epsilon && py + ph <= bottom + epsilon;
    };

    // These four source rectangles are kMenuPicture[145], [144], [10] and [11].
    // Each can be replaced independently by a named image in textures/hd/.
    auto namedPiece = [&](const char* name, float sourceX, float sourceY, float sourceW, float sourceH) {
        if (!inside(sourceX, sourceY, sourceX + sourceW, sourceY + sourceH) ||
            !loadIconAtlas(name, sourceW / sourceH, true))
            return false;
        const Texture& tex = iconAtlases_.at(name).texture;
        // Keep the menu's logical destination geometry (w/h). Renderer::mapScreen projects it
        // to the current drawable/window resolution; do not clamp it to the atlas crop's texels
        // or to the Vita's 960x544. Only the UVs follow the external image's actual dimensions.
        const float sx = float(tex.width) / sourceW, sy = float(tex.height) / sourceH;
        r_->drawQuadUV(tex, X(x) * kScale, Y(y) * kScale, w * K() * kScale, h * K() * kScale,
                       (px - sourceX) * sx, (py - sourceY) * sy, pw * sx, ph * sy, r, g, b, alpha);
        return true;
    };
    // Optional text-panel backgrounds from window_hd: kMenuPicture[12], [8], [9] and [17].
    // Keep each atlas crop's original aspect ratio; missing files retain the built-in artwork.
    if (namedPiece("text_panel_wide", 0.0f, 1408.0f, 960.0f, 192.0f) ||
        namedPiece("text_panel_dark", 0.0f, 1600.0f, 512.0f, 96.0f) ||
        namedPiece("text_panel_highlight", 512.0f, 1600.0f, 512.0f, 96.0f) ||
        namedPiece("text_panel_light", 0.0f, 1696.0f, 672.0f, 136.0f) ||
        namedPiece("button_up", 1712.0f, 28.0f, 164.0f, 56.0f) ||
        namedPiece("button_down", 1880.0f, 28.0f, 164.0f, 56.0f) ||
        namedPiece("star_black", 1960.0f, 0.0f, 28.0f, 28.0f) ||
        namedPiece("star", 1988.0f, 0.0f, 28.0f, 28.0f))
        return;

    // Field action icons: MAP, CAMP, SAVE, encounters on and encounters off.
    // The source pieces have different native sizes; icons_field packs them into 112x112 cells,
    // centring the four 80x80 icons without resampling and keeping CAMP at its native 112x112.
    int fieldIconSlot = -1;
    float fieldSrcX = 0.0f, fieldSrcY = 0.0f, fieldSrcSize = 0.0f;
    if (inside(kFieldMapX, kFieldMapY, kFieldMapX + kFieldSmallSize, kFieldMapY + kFieldSmallSize)) {
        fieldIconSlot = 0; fieldSrcX = kFieldMapX; fieldSrcY = kFieldMapY; fieldSrcSize = kFieldSmallSize;
    } else if (inside(kFieldCampX, kFieldCampY, kFieldCampX + kFieldCampSize, kFieldCampY + kFieldCampSize)) {
        fieldIconSlot = 1; fieldSrcX = kFieldCampX; fieldSrcY = kFieldCampY; fieldSrcSize = kFieldCampSize;
    } else if (inside(kFieldSaveX, kFieldSaveY, kFieldSaveX + kFieldSmallSize, kFieldSaveY + kFieldSmallSize)) {
        fieldIconSlot = 2; fieldSrcX = kFieldSaveX; fieldSrcY = kFieldSaveY; fieldSrcSize = kFieldSmallSize;
    } else if (inside(kFieldEncounterOnX, kFieldEncounterOnY,
                      kFieldEncounterOnX + kFieldSmallSize, kFieldEncounterOnY + kFieldSmallSize)) {
        fieldIconSlot = 3; fieldSrcX = kFieldEncounterOnX; fieldSrcY = kFieldEncounterOnY; fieldSrcSize = kFieldSmallSize;
    } else if (inside(kFieldEncounterOffX, kFieldEncounterOffY,
                      kFieldEncounterOffX + kFieldSmallSize, kFieldEncounterOffY + kFieldSmallSize)) {
        fieldIconSlot = 4; fieldSrcX = kFieldEncounterOffX; fieldSrcY = kFieldEncounterOffY; fieldSrcSize = kFieldSmallSize;
    }
    if (fieldIconSlot >= 0) {
        const float pad = (kFieldCell - fieldSrcSize) * 0.5f;
        atlasX = float(fieldIconSlot) * kFieldCell + pad + (px - fieldSrcX);
        atlasY = pad + (py - fieldSrcY);
        atlasW = kFieldAtlasW;
        atlasH = kFieldAtlasH;
        if (loadIconAtlas("icons_field", atlasW / atlasH)) {
            const Texture& tex = iconAtlases_.at("icons_field").texture;
            const float sx = float(tex.width) / atlasW, sy = float(tex.height) / atlasH;
            r_->drawQuadUV(tex, X(x) * kScale, Y(y) * kScale, w * K() * kScale, h * K() * kScale,
                           atlasX * sx, atlasY * sy, pw * sx, ph * sy, r, g, b, alpha);
            return;
        }
    }

    // Circular "!" sign: distinct from the NPC speech balloon and the small "i" status marker.
    if (inside(kCircleExclamationX, kCircleExclamationY,
               kCircleExclamationX + kCircleExclamationW, kCircleExclamationY + kCircleExclamationH)) {
        atlasX = px - kCircleExclamationX;
        atlasY = py - kCircleExclamationY;
        atlasW = kCircleExclamationW;
        atlasH = kCircleExclamationH;
        if (loadIconAtlas("icon_exclamation_circle", atlasW / atlasH)) {
            const Texture& tex = iconAtlases_.at("icon_exclamation_circle").texture;
            const float sx = float(tex.width) / atlasW, sy = float(tex.height) / atlasH;
            r_->drawQuadUV(tex, X(x) * kScale, Y(y) * kScale, w * K() * kScale, h * K() * kScale,
                           atlasX * sx, atlasY * sy, pw * sx, ph * sy, r, g, b, alpha);
            return;
        }
    }
    // Four lower control icons: red/cyan return, square and minus, each a 64x64 source cell.
    else if (inside(kControlsX, kControlsY, kControlsX + 4.0f * kControlsCell, kControlsY + kControlsCell)) {
        const int slot = std::clamp(int((px - kControlsX) / kControlsCell), 0, 3);
        const float cellX = kControlsX + float(slot) * kControlsCell;
        if (px + pw <= cellX + kControlsCell + epsilon) {
            atlasX = float(slot) * kControlsCell + (px - cellX);
            atlasY = py - kControlsY;
            atlasW = kControlsAtlasW;
            atlasH = kControlsAtlasH;
            if (loadIconAtlas("icons_controls", atlasW / atlasH)) {
                const Texture& tex = iconAtlases_.at("icons_controls").texture;
                const float sx = float(tex.width) / atlasW, sy = float(tex.height) / atlasH;
                r_->drawQuadUV(tex, X(x) * kScale, Y(y) * kScale, w * K() * kScale, h * K() * kScale,
                               atlasX * sx, atlasY * sy, pw * sx, ph * sy, r, g, b, alpha);
                return;
            }
        }
    }
    // Double-chevron fast-forward icon (the fifth cell of icons_controls).
    else if (inside(kFastForwardX, kFastForwardY,
                    kFastForwardX + kControlsCell, kFastForwardY + kControlsCell)) {
        atlasX = 4.0f * kControlsCell + (px - kFastForwardX);
        atlasY = py - kFastForwardY;
        atlasW = kControlsAtlasW;
        atlasH = kControlsAtlasH;
        if (loadIconAtlas("icons_controls", atlasW / atlasH)) {
            const Texture& tex = iconAtlases_.at("icons_controls").texture;
            const float sx = float(tex.width) / atlasW, sy = float(tex.height) / atlasH;
            r_->drawQuadUV(tex, X(x) * kScale, Y(y) * kScale, w * K() * kScale, h * K() * kScale,
                           atlasX * sx, atlasY * sy, pw * sx, ph * sy, r, g, b, alpha);
            return;
        }
    }

    // Element markers and battle status icons (18 cells, each 40x40 source pixels).
    // drawBattleStatus() selects these with the original 20x20 menu-unit coordinates.
    if (inside(kStatusX, kStatusY, kStatusX + kStatusW, kStatusY + kStatusH)) {
        atlasX = px - kStatusX;
        atlasY = py - kStatusY;
        atlasW = kStatusW;
        atlasH = kStatusH;
        if (loadIconAtlas("status_icons", atlasW / atlasH)) {
            const Texture& tex = iconAtlases_.at("status_icons").texture;
            const float sx = float(tex.width) / atlasW, sy = float(tex.height) / atlasH;
            r_->drawQuadUV(tex, X(x) * kScale, Y(y) * kScale, w * K() * kScale, h * K() * kScale,
                           atlasX * sx, atlasY * sy, pw * sx, ph * sy, r, g, b, alpha);
            return;
        }
    }
    // Four upper rows of item icons (16 columns x 4 rows).
    else if (inside(kItemsX, kItemsY, kItemsX + kItemsW, kItemsY + kItemsH)) {
        atlasX = px - kItemsX;
        atlasY = py - kItemsY;
        atlasW = kItemsW;
        atlasH = kItemsH;
        if (loadIconAtlas("icons_items", atlasW / atlasH)) {
            const Texture& tex = iconAtlases_.at("icons_items").texture;
            const float sx = float(tex.width) / atlasW, sy = float(tex.height) / atlasH;
            r_->drawQuadUV(tex, X(x) * kScale, Y(y) * kScale, w * K() * kScale, h * K() * kScale,
                           atlasX * sx, atlasY * sy, pw * sx, ph * sy, r, g, b, alpha);
            return;
        }
    }
    // Two rows of round menu icons.
    else if (inside(kRoundX, kRoundY, kRoundX + kRoundW, kRoundY + kRoundH)) {
        atlasX = px - kRoundX;
        atlasY = py - kRoundY;
        atlasW = kRoundW;
        atlasH = kRoundH;
        if (loadIconAtlas("icons_round", atlasW / atlasH)) {
            const Texture& tex = iconAtlases_.at("icons_round").texture;
            const float sx = float(tex.width) / atlasW, sy = float(tex.height) / atlasH;
            r_->drawQuadUV(tex, X(x) * kScale, Y(y) * kScale, w * K() * kScale, h * K() * kScale,
                           atlasX * sx, atlasY * sy, pw * sx, ph * sy, r, g, b, alpha);
            return;
        }
    }
    // Five gold/orange equipment icons, including the ring on the right.
    else if (inside(kItems2X, kItems2Y, kItems2X + kItems2W, kItems2Y + kItems2H)) {
        atlasX = px - kItems2X;
        atlasY = py - kItems2Y;
        atlasW = kItems2W;
        atlasH = kItems2H;
        if (loadIconAtlas("icons_items2", atlasW / atlasH)) {
            const Texture& tex = iconAtlases_.at("icons_items2").texture;
            const float sx = float(tex.width) / atlasW, sy = float(tex.height) / atlasH;
            r_->drawQuadUV(tex, X(x) * kScale, Y(y) * kScale, w * K() * kScale, h * K() * kScale,
                           atlasX * sx, atlasY * sy, pw * sx, ph * sy, r, g, b, alpha);
            return;
        }
    }
    // Missing HD replacement or a rectangle outside the four named areas:
    // keep the original atlas, including character portraits, unchanged.
    r_->drawQuadUV(*sheet_, X(x) * kScale, Y(y) * kScale, w * K() * kScale, h * K() * kScale,
                   px, py, pw, ph, r, g, b, alpha);
}

void MenuPainter::piece(float x, float y, float u, float v, float w, float h, float alpha, float r, float g, float b) {
    sheetPiece(x, y, w, h, u, v, w, h, alpha, r, g, b);
}

void MenuPainter::pieceTo(float x, float y, float w, float h, float u, float v, float uw, float vh, float alpha, float r,
                          float g, float b) {
    sheetPiece(x, y, w, h, u, v, uw, vh, alpha, r, g, b);
}

bool MenuPainter::namedIcon(const std::string& name, float x, float y, float w, float h,
                            float expectedAspect, float alpha) {
    if (!r_ || alpha <= 0.001f || w <= 0.0f || h <= 0.0f ||
        !loadIconAtlas(name, expectedAspect))
        return false;

    const Texture& tex = iconAtlases_.at(name).texture;
    r_->drawQuad(tex, X(x) * kScale, Y(y) * kScale, w * K() * kScale, h * K() * kScale,
                 1, 1, 1, alpha);
    return true;
}

bool MenuPainter::namedIconScreen(const std::string& name, float x, float y, float w, float h,
                                  float sourceWidth, float sourceHeight, float alpha) {
    if (!r_ || alpha <= 0.001f || w <= 0.0f || h <= 0.0f ||
        !loadIconAtlas(name, sourceWidth / sourceHeight))
        return false;

    const Texture& tex = iconAtlases_.at(name).texture;
    SDL_Log("HD named icon %s: drawing full texture %dx%d in screen coordinates from %s",
            name.c_str(), tex.width, tex.height, iconAtlasDir_.c_str());
    // drawWinPiece() uses raw renderer coordinates, not MenuPainter's half-scale menu units.
    r_->drawQuad(tex, x, y, w, h, 1, 1, 1, alpha);
    return true;
}

bool MenuPainter::atlasIconScreenPiece(const std::string& name, float x, float y, float w, float h,
                                          float atlasWidth, float atlasHeight, float u, float v,
                                          float sourceWidth, float sourceHeight, float alpha) {
    if (!r_ || alpha <= 0.001f || w <= 0.0f || h <= 0.0f ||
        atlasWidth <= 0.0f || atlasHeight <= 0.0f || sourceWidth <= 0.0f || sourceHeight <= 0.0f ||
        u < 0.0f || v < 0.0f || u + sourceWidth > atlasWidth || v + sourceHeight > atlasHeight ||
        !loadIconAtlas(name, atlasWidth / atlasHeight))
        return false;

    const Texture& tex = iconAtlases_.at(name).texture;
    const float sx = float(tex.width) / atlasWidth, sy = float(tex.height) / atlasHeight;
    SDL_Log("HD icon atlas %s: drawing cell %.0f,%.0f %.0fx%.0f in screen coordinates from %s",
            name.c_str(), u, v, sourceWidth, sourceHeight, iconAtlasDir_.c_str());
    r_->drawQuadUV(tex, x, y, w, h, u * sx, v * sy, sourceWidth * sx, sourceHeight * sy,
                   1, 1, 1, alpha);
    return true;
}

void MenuPainter::image(const Texture& tex, float x, float y, float w, float h, float alpha) {
    if (!r_ || !tex.id || alpha <= 0.001f) return;
    r_->drawQuad(tex, X(x) * kScale, Y(y) * kScale, w * K() * kScale, h * K() * kScale, 1, 1, 1, alpha);
}

void MenuPainter::imagePiece(const Texture& tex, float x, float y, float u, float v, float w, float h, float alpha) {
    if (!r_ || !tex.id || alpha <= 0.001f) return;
    r_->drawQuadUV(tex, X(x) * kScale, Y(y) * kScale, w * K() * kScale, h * K() * kScale, u, v, w, h, 1, 1, 1, alpha);
}

void MenuPainter::imagePieceTo(const Texture& tex, float x, float y, float w, float h, float u, float v, float uw, float vh,
                               float alpha, float r, float g, float b) {
    if (!r_ || !tex.id || alpha <= 0.001f) return;
    r_->drawQuadUV(tex, X(x) * kScale, Y(y) * kScale, w * K() * kScale, h * K() * kScale, u, v, uw, vh, r, g, b, alpha);
}

void MenuPainter::picture(int pict, float x, float y, float alpha) {
    if (pict < 0 || pict >= kNumMenuPictures) return;
    const short* p = kMenuPicture[pict];
    piece(x, y, p[0], p[1], p[2], p[3], alpha);
}

void MenuPainter::stretch(int pict, float x, float y, float w, float h, float alpha) {
    if (pict < 0 || pict >= kNumMenuPictures || !r_ || !sheet_ || !sheet_->id || alpha <= 0.001f) return;
    const short* p = kMenuPicture[pict];
    sheetPiece(x, y, w, h, p[0], p[1], p[2], p[3], alpha, 1, 1, 1);
}

void MenuPainter::quad(float x, float y, float w, float h, const float* left, const float* right) {
    if (!r_ || w <= 0 || h <= 0) return;
    const float opacity = std::clamp(std::max(left[3], right[3]), 0.0f, 1.0f);
    if (opacity <= 0.001f) return;

    const auto byte = [](float v) {
        return uint8_t(std::lround(std::clamp(v, 0.0f, 1.0f) * 255.0f));
    };
    const float leftAlpha = std::clamp(left[3] / opacity, 0.0f, 1.0f);
    const float rightAlpha = std::clamp(right[3] / opacity, 0.0f, 1.0f);
    const std::array<uint8_t, 8> key = {
        byte(left[0]), byte(left[1]), byte(left[2]),
        byte(right[0]), byte(right[1]), byte(right[2]),
        byte(leftAlpha), byte(rightAlpha)
    };

    auto it = gradients_.find(key);
    if (it == gradients_.end()) {
        // A single 1024-sample texture is linearly filtered by both UI backends.
        // This removes the alpha hairlines and hard seams from adjacent flat quads.
        constexpr int kGradientWidth = 1024;
        Image img;
        img.width = kGradientWidth;
        img.height = 1;
        img.rgba.resize(size_t(kGradientWidth) * 4);
        for (int i = 0; i < kGradientWidth; ++i) {
            const float t = float(i) / float(kGradientWidth - 1);
            uint8_t* pixel = img.rgba.data() + size_t(i) * 4;
            for (int c = 0; c < 3; ++c)
                pixel[c] = byte(float(key[size_t(c)]) / 255.0f * (1 - t) +
                                float(key[size_t(c + 3)]) / 255.0f * t);
            pixel[3] = byte(float(key[6]) / 255.0f * (1 - t) + float(key[7]) / 255.0f * t);
        }
        Texture tex = r_->upload(img);
        if (!tex.id) return;
        it = gradients_.emplace(key, tex).first;
    }
    r_->drawQuad(it->second, X(x) * kScale, Y(y) * kScale, w * K() * kScale, h * K() * kScale,
                 1, 1, 1, opacity);
}

// Recreate the source atlas's 144-unit black disc as a cached alpha texture.
// Its interior is uniformly 0xB1 opaque and its edge is antialiased at the source's 288px density.
// The message-board marker is picture 13 (20x22). Its arrow has five atlas poses:
// it moves down by one unit at a time, then returns. Keep one antialiased arrow texture and
// translate it by a fractional frame so 60/120 Hz rendering is not limited to the five atlas poses.
// The underline remains still; polygon insets give the arrow a sharp, pointed outline.
void MenuPainter::scrollDownMarker(float x, float y, float frame, float alpha) {
    if (!r_ || alpha <= 0.001f) return;
    constexpr int kSupersample = 8;
    constexpr int kPadPixels = 2;
    constexpr int kSamplesPerPixel = kSupersample * kSupersample;
    const float outputScale = r_->pixelScale() * K();
    const int coreW = std::max(8, int(std::ceil(20.0f * kScale * outputScale)));
    const int coreH = std::max(8, int(std::ceil(11.0f * kScale * outputScale)));

    if (!scrollMarkerTex_.id || scrollMarkerCoreW_ != coreW || scrollMarkerCoreH_ != coreH) {
        r_->destroy(scrollMarkerTex_);
        scrollMarkerCoreW_ = scrollMarkerCoreH_ = 0;

        Image high;
        high.width = (coreW + 2 * kPadPixels) * kSupersample;
        high.height = (coreH + 2 * kPadPixels) * kSupersample;
        high.rgba.resize(size_t(high.width) * size_t(high.height) * 4, 0);
        const float unitX = float(coreW) / 20.0f;
        const float unitY = float(coreH) / 11.0f;
        const float padX = float(kPadPixels) / unitX;
        const float padY = float(kPadPixels) / unitY;

        // Outer triangle and its inset: unlike a stroked line with round caps, both
        // polygons retain the original's pointed base corners and tip.
        const float ax = 0.0f, ay = 0.0f;
        const float bx = 18.0f, by = 0.0f;
        const float cx = 9.0f, cy = 10.5f;
        const float iax = 0.8f, iay = 0.8f;
        const float ibx = 17.2f, iby = 0.8f;
        const float icx = 9.0f, icy = 9.2f;
        auto cross = [](float x0, float y0, float x1, float y1, float px, float py) {
            return (x1 - x0) * (py - y0) - (y1 - y0) * (px - x0);
        };
        auto insideTriangle = [&](float px, float py, float x0, float y0,
                                  float x1, float y1, float x2, float y2) {
            const float c0 = cross(x0, y0, x1, y1, px, py);
            const float c1 = cross(x1, y1, x2, y2, px, py);
            const float c2 = cross(x2, y2, x0, y0, px, py);
            return (c0 >= 0.0f && c1 >= 0.0f && c2 >= 0.0f) ||
                   (c0 <= 0.0f && c1 <= 0.0f && c2 <= 0.0f);
        };

        for (int sy = 0; sy < high.height; ++sy) {
            const float py = (float(sy) + 0.5f) / (float(kSupersample) * unitY) - padY;
            for (int sx = 0; sx < high.width; ++sx) {
                const float px = (float(sx) + 0.5f) / (float(kSupersample) * unitX) - padX;
                if (!insideTriangle(px, py, ax, ay, bx, by, cx, cy)) continue;
                const bool fill = insideTriangle(px, py, iax, iay, ibx, iby, icx, icy);
                uint8_t* pixel = high.rgba.data() +
                    (size_t(sy) * size_t(high.width) + size_t(sx)) * 4;
                pixel[0] = pixel[1] = pixel[2] = fill ? 0xD9 : 0;
                pixel[3] = 255;
            }
        }

        Image arrow;
        arrow.width = coreW + 2 * kPadPixels;
        arrow.height = coreH + 2 * kPadPixels;
        arrow.rgba.resize(size_t(arrow.width) * size_t(arrow.height) * 4, 0);
        for (int oy = 0; oy < arrow.height; ++oy) {
            for (int ox = 0; ox < arrow.width; ++ox) {
                int covered = 0, red = 0, green = 0, blue = 0;
                for (int yy = 0; yy < kSupersample; ++yy) {
                    for (int xx = 0; xx < kSupersample; ++xx) {
                        const int hx = ox * kSupersample + xx;
                        const int hy = oy * kSupersample + yy;
                        const uint8_t* sample = high.rgba.data() +
                            (size_t(hy) * size_t(high.width) + size_t(hx)) * 4;
                        if (!sample[3]) continue;
                        ++covered;
                        red += sample[0];
                        green += sample[1];
                        blue += sample[2];
                    }
                }
                uint8_t* pixel = arrow.rgba.data() +
                    (size_t(oy) * size_t(arrow.width) + size_t(ox)) * 4;
                pixel[3] = uint8_t((covered * 255 + kSamplesPerPixel / 2) / kSamplesPerPixel);
                if (covered) {
                    pixel[0] = uint8_t((red + covered / 2) / covered);
                    pixel[1] = uint8_t((green + covered / 2) / covered);
                    pixel[2] = uint8_t((blue + covered / 2) / covered);
                }
            }
        }
        scrollMarkerTex_ = r_->upload(arrow);
        if (!scrollMarkerTex_.id) return;
        scrollMarkerCoreW_ = coreW;
        scrollMarkerCoreH_ = coreH;
    }

    const float arrowFrame = std::clamp(frame, 0.0f, 4.0f);
    const float padMenu = float(kPadPixels) / (r_->pixelScale() * K() * kScale);
    r_->drawQuad(scrollMarkerTex_, X(x - padMenu) * kScale,
                 Y(y + arrowFrame - padMenu) * kScale,
                 (20.0f + 2.0f * padMenu) * K() * kScale,
                 (11.0f + 2.0f * padMenu) * K() * kScale, 1, 1, 1, alpha);

    // The 14x4 underline stays fixed while the arrow moves: black frame, dark-grey inset.
    r_->fillRect(X(x + 2.0f) * kScale, Y(y + 13.0f) * kScale,
                 14.0f * K() * kScale, 4.0f * K() * kScale, 0, 0, 0, alpha);
    constexpr float inset = 0x85 / 255.0f;
    r_->fillRect(X(x + 3.0f) * kScale, Y(y + 14.0f) * kScale,
                 12.0f * K() * kScale, 2.0f * K() * kScale, inset, inset, inset, alpha);
}

void MenuPainter::disc(float x, float y, float diameter, float alpha) {
    if (!r_ || alpha <= 0.001f || diameter <= 0.0f) return;
    constexpr int kSupersample = 8;
    constexpr int kPadPixels = 2;
    constexpr int kSamplesPerPixel = kSupersample * kSupersample;
    const float outputScale = r_->pixelScale() * K();
    const int corePixels = std::max(8, int(std::ceil(diameter * kScale * outputScale)));
    if (!resultDiscTex_.id || resultDiscCorePixels_ != corePixels) {
        r_->destroy(resultDiscTex_);
        resultDiscCorePixels_ = 0;

        Image high;
        high.width = (corePixels + 2 * kPadPixels) * kSupersample;
        high.height = high.width;
        high.rgba.resize(size_t(high.width) * size_t(high.height) * 4, 0);
        const float centre = float(corePixels) * 0.5f + float(kPadPixels);
        // Keep the source circle's 143.5/144 radius ratio and 0xB1 interior alpha.
        const float radius = float(corePixels) * (143.5f / 288.0f);
        constexpr uint8_t kAtlasAlpha = 0xB1;

        for (int sy = 0; sy < high.height; ++sy) {
            const float py = (float(sy) + 0.5f) / float(kSupersample);
            for (int sx = 0; sx < high.width; ++sx) {
                const float px = (float(sx) + 0.5f) / float(kSupersample);
                const float dx = px - centre, dy = py - centre;
                if (dx * dx + dy * dy > radius * radius) continue;
                uint8_t* pixel = high.rgba.data() +
                    (size_t(sy) * size_t(high.width) + size_t(sx)) * 4;
                pixel[0] = 0;
                pixel[1] = 0;
                pixel[2] = 0;
                pixel[3] = kAtlasAlpha;
            }
        }

        Image circle;
        circle.width = corePixels + 2 * kPadPixels;
        circle.height = circle.width;
        circle.rgba.resize(size_t(circle.width) * size_t(circle.height) * 4, 0);
        for (int oy = 0; oy < circle.height; ++oy) {
            for (int ox = 0; ox < circle.width; ++ox) {
                int alphaSum = 0;
                for (int yy = 0; yy < kSupersample; ++yy) {
                    for (int xx = 0; xx < kSupersample; ++xx) {
                        const int hx = ox * kSupersample + xx;
                        const int hy = oy * kSupersample + yy;
                        const uint8_t* sample = high.rgba.data() +
                            (size_t(hy) * size_t(high.width) + size_t(hx)) * 4;
                        alphaSum += sample[3];
                    }
                }
                uint8_t* pixel = circle.rgba.data() +
                    (size_t(oy) * size_t(circle.width) + size_t(ox)) * 4;
                pixel[0] = 0;
                pixel[1] = 0;
                pixel[2] = 0;
                pixel[3] = uint8_t((alphaSum + kSamplesPerPixel / 2) / kSamplesPerPixel);
            }
        }
        resultDiscTex_ = r_->upload(circle);
        if (!resultDiscTex_.id) return;
        resultDiscCorePixels_ = corePixels;
    }

    const float padMenu = float(kPadPixels) / (r_->pixelScale() * K() * kScale);
    r_->drawQuad(resultDiscTex_, X(x - padMenu) * kScale, Y(y - padMenu) * kScale,
                 (diameter + 2.0f * padMenu) * K() * kScale,
                 (diameter + 2.0f * padMenu) * K() * kScale, 1, 1, 1, alpha);
}
void MenuPainter::slant(float x, float y, float w, float h, float lean, const float* left, const float* right) {
    if (!r_) return;
    const int strips = left[3] == right[3] && left[0] == right[0] && left[1] == right[1] && left[2] == right[2]
                           ? 1 : std::max(1, int(w * kScale / 4));
    for (int i = 0; i < strips; ++i) {
        const float t = (i + 0.5f) / strips;
        float c[4];
        for (int k = 0; k < 4; ++k) c[k] = left[k] + (right[k] - left[k]) * t;
        const float x0 = x + w * i / strips, x1 = x + w * (i + 1) / strips + (i + 1 < strips ? 0.01f : 0.0f);
        const float xy[8] = {X(x0 + lean) * kScale, Y(y) * kScale,     X(x1 + lean) * kScale, Y(y) * kScale,
                             X(x1) * kScale,        Y(y + h) * kScale, X(x0) * kScale,        Y(y + h) * kScale};
        r_->fillQuad(xy, c[0], c[1], c[2], c[3]);
    }
}

MenuPainter::Cached& MenuPainter::rasterise(const std::string& s, float size, bool perGlyphVerticalGradient,
                                                     bool darkVerticalGradient, float letterSpacing,
                                                     bool scenarioVerticalGradient,
                                                     const float* gradientTop, const float* gradientBottom) {
    const float density = std::max(1.0f, std::round(r_->pixelScale() * 4.0f) / 4.0f);
    // The fixed edge is one menu unit wide. Rasterise with that transparent border at the
    // actual pixel density, then combine the glyph alpha into a single antialiased outline.
    const int pad = cleanOutline_ && outline_ ? std::max(1, int(std::ceil(kScale * K() * density))) : 0;
    const bool customGradient = gradientTop && gradientBottom;
    const std::string key = s + '\x01' + std::to_string(int(size * 10)) + '\x02' + std::to_string(pad) +
                            (scenarioVerticalGradient ? "\x03s" : darkVerticalGradient ? "\x03d" : perGlyphVerticalGradient ? "\x03g" : "\x03p") +
                            std::string("\x04") + std::to_string(int(std::lround(letterSpacing * 1000))) +
                            "\x05" + std::to_string(reinterpret_cast<std::uintptr_t>(font_)) +
                            (customGradient ? "\x06" + std::to_string(int(std::lround(gradientTop[0] * 255))) + "," +
                                std::to_string(int(std::lround(gradientTop[1] * 255))) + "," +
                                std::to_string(int(std::lround(gradientTop[2] * 255))) + ":" +
                                std::to_string(int(std::lround(gradientBottom[0] * 255))) + "," +
                                std::to_string(int(std::lround(gradientBottom[1] * 255))) + "," +
                                std::to_string(int(std::lround(gradientBottom[2] * 255))) : std::string());
    Cached& c = text_[key];
    const int generation = font_ ? font_->generation() : -2;
    if (c.tex.id && c.density == density && c.generation == generation && (pad == 0 || c.edgeTex.id)) return c;
    // Release the compute output before its descriptor's source image.
    r_->destroy(c.edgeTex);
    r_->destroy(c.tex);
    c = Cached();
    if (!font_ || !font_->loaded() || s.empty()) return c;
    Image img;
    const float em = size * kScale * density;
    if (!font_->rasterise({s}, em, em * 1.2f, pad, img,
                          customGradient ? false : perGlyphVerticalGradient,
                          customGradient ? false : darkVerticalGradient,
                          letterSpacing * kScale * K() * density,
                          customGradient ? false : scenarioVerticalGradient)) return c;

    if (customGradient) {
        int firstInkRow = img.height, lastInkRow = -1;
        for (int y = 0; y < img.height; ++y) {
            for (int x = 0; x < img.width; ++x) {
                const size_t at = (size_t(y) * size_t(img.width) + size_t(x)) * 4u;
                if (img.rgba[at + 3] != 0) {
                    firstInkRow = std::min(firstInkRow, y);
                    lastInkRow = std::max(lastInkRow, y);
                }
            }
        }
        if (lastInkRow >= firstInkRow) {
            const float span = float(std::max(1, lastInkRow - firstInkRow));
            for (int y = firstInkRow; y <= lastInkRow; ++y) {
                const float t = float(y - firstInkRow) / span;
                const float colour[3] = {
                    gradientTop[0] + (gradientBottom[0] - gradientTop[0]) * t,
                    gradientTop[1] + (gradientBottom[1] - gradientTop[1]) * t,
                    gradientTop[2] + (gradientBottom[2] - gradientTop[2]) * t
                };
                for (int x = 0; x < img.width; ++x) {
                    uint8_t* pixel = img.rgba.data() + (size_t(y) * size_t(img.width) + size_t(x)) * 4u;
                    if (!pixel[3]) continue;
                    pixel[0] = uint8_t(std::lround(std::clamp(colour[0], 0.0f, 1.0f) * 255.0f));
                    pixel[1] = uint8_t(std::lround(std::clamp(colour[1], 0.0f, 1.0f) * 255.0f));
                    pixel[2] = uint8_t(std::lround(std::clamp(colour[2], 0.0f, 1.0f) * 255.0f));
                }
            }
        }
    }

    c.tex = r_->upload(img);
    c.pad = float(pad) / density;
    c.w = float(img.width - 2 * pad) / density;
    c.h = float(img.height - 2 * pad) / density;
    c.density = density;
    c.generation = generation;
    if (pad > 0) {
        // Vulkan computes the disk dilation from the already-uploaded glyph image.
        // Other backends and unsupported Vulkan devices retain the reference CPU path.
        c.edgeTex = r_->makeGlyphOutline(c.tex, pad);
        if (!c.edgeTex.id) {
            Image outline;
            if (makeGlyphOutline(img, pad, outline)) c.edgeTex = r_->upload(outline);
        }
    }
    return c;
}

// Original mode: the game's eight copies, each one menu unit off in the opposite colour.
void MenuPainter::edge(const Texture& tex, float x, float y, float w, float h, float k, float alpha) {
    if (!outline_) return;
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx)
            if (dx || dy) r_->drawQuad(tex, X(x + float(dx)) * kScale, Y(y + float(dy)) * kScale, w, h, k, k, k, alpha);
}

void MenuPainter::text(const std::string& s, float x, float y, bool dark, float alpha, float size,
                       bool verticalGradient, bool darkGradient, bool noOutline, float letterSpacing,
                       bool scenarioVerticalGradient) {
    if (!r_ || s.empty() || alpha <= 0.001f) return;
    Cached& c = rasterise(s, menuSize(size) * K(), verticalGradient, darkGradient, letterSpacing, scenarioVerticalGradient);
    if (!c.tex.id) return;
    const float x0 = X(x) * kScale - c.pad, y0 = Y(y) * kScale - c.pad;
    const float w = c.w + 2 * c.pad, h = c.h + 2 * c.pad;
    const float k = dark && !darkGradient ? 0.0f : 1.0f;
    if (!noOutline) {
        if (outline_ && cleanOutline_ && c.edgeTex.id) {
            const float edge = dark ? 1.0f : 0.0f;
            r_->drawQuad(c.edgeTex, x0, y0, w, h, edge, edge, edge, alpha);
        } else if (!cleanOutline_) {
            edge(c.tex, x, y, c.w, c.h, dark ? 1.0f : 0.0f, alpha);
        }
    }
    // RGB in the cached texture is shaded independently per glyph; alpha remains the glyph mask.
    // Draw once with white tint so the per-character ramp is preserved and transparent pixels stay clear.
    r_->drawQuad(c.tex, x0, y0, w, h, k, k, k, alpha);
}

void MenuPainter::textTint(const std::string& s, float x, float y, float r, float g, float b, float alpha, float size,
                           bool verticalGradient) {
    if (!r_ || s.empty() || alpha <= 0.001f) return;
    Cached& c = rasterise(s, menuSize(size) * K(), verticalGradient);
    if (!c.tex.id) return;
    const float x0 = X(x) * kScale - c.pad, y0 = Y(y) * kScale - c.pad;
    const float w = c.w + 2 * c.pad, h = c.h + 2 * c.pad;
    const float edgeColor = r + g + b > 0.01f ? 0.0f : 1.0f;
    if (outline_ && cleanOutline_ && c.edgeTex.id)
        r_->drawQuad(c.edgeTex, x0, y0, w, h, edgeColor, edgeColor, edgeColor, alpha);
    else if (!cleanOutline_)
        edge(c.tex, x, y, c.w, c.h, edgeColor, alpha);
    r_->drawQuad(c.tex, x0, y0, w, h, r, g, b, alpha);
}

void MenuPainter::textTintCentred(const std::string& s, float x, float y, float r, float g, float b,
                                  float alpha, float size, bool verticalGradient) {
    if (!r_ || s.empty()) return;
    const Cached& c = rasterise(s, menuSize(size) * K(), verticalGradient);
    textTint(s, x, y - c.h / kScale / K() / 2.0f, r, g, b, alpha, size, verticalGradient);
}

void MenuPainter::textGradientCentred(const std::string& s, float x, float y,
                                           const float* top, const float* bottom, float alpha, float size) {
    if (!r_ || s.empty() || !top || !bottom || alpha <= 0.001f) return;
    Cached& c = rasterise(s, menuSize(size) * K(), false, false, 0, false, top, bottom);
    if (!c.tex.id) return;
    const float x0 = X(x) * kScale - c.pad, y0 = Y(y) * kScale - c.pad;
    const float w = c.w + 2 * c.pad, h = c.h + 2 * c.pad;
    if (outline_) {
        if (cleanOutline_ && c.edgeTex.id)
            r_->drawQuad(c.edgeTex, x0, y0, w, h, 0, 0, 0, alpha);
        else if (!cleanOutline_)
            edge(c.tex, x, y, c.w, c.h, 0, alpha);
    }
    r_->drawQuad(c.tex, x0, y0, w, h, 1, 1, 1, alpha);
}

void MenuPainter::textCentred(const std::string& s, float x, float y, bool dark, float alpha, float size,
                                bool verticalGradient, bool darkGradient, bool noOutline, float letterSpacing,
                                bool scenarioVerticalGradient) {
    if (!r_ || s.empty()) return;
    const Cached& c = rasterise(s, menuSize(size) * K(), verticalGradient, darkGradient, letterSpacing, scenarioVerticalGradient);
    text(s, x, y - c.h / kScale / K() / 2, dark, alpha, size, verticalGradient, darkGradient, noOutline, letterSpacing, scenarioVerticalGradient);
}

float MenuPainter::textWidth(const std::string& s, float size, float letterSpacing) {
    if (!r_ || s.empty()) return 0;
    return rasterise(s, menuSize(size) * K(), false, false, letterSpacing).w / kScale / K();
}

float MenuPainter::baselineFromCentre(float size) const {
    return font_ && font_->loaded() ? menuSize(size) * font_->baselineFromCentreEm() : 0.0f;
}

float MenuPainter::glyphInkCentreFromCentre(const std::string& sample, float size) const {
    return font_ && font_->loaded() ? menuSize(size) * font_->glyphInkCentreFromCentreEm(sample) : 0.0f;
}

// Rebuild the window_hd section headings (World Select, Results, Camp, Shop, Options, Scenarios).
// The old pictures baked the words into a white strip fading to transparency at the right.
void MenuPainter::headingStrip(float x, float y, const std::string& label, float alpha, float width, float textSize, float textOffset, bool fullWidthFade) {
    if (!r_ || label.empty() || alpha <= 0.001f || width <= 20.0f) return;
    (void)textOffset; // sprite-specific baked-title offsets are replaced by baseline alignment.
    const float solid[4] = {1, 1, 1, alpha}, clear[4] = {1, 1, 1, 0};
    const float stripY = y + 16.0f;
    // window_hd's Camp sprite: a 2-unit vertical start mark, a 2-unit transparent gap,
    // 84 units of solid white, then the 116-unit fade to transparency (204 units total).
    quad(x, stripY, 2.0f, 16.0f, solid, solid);
    quad(x + 4.0f, stripY, std::min(84.0f, width - 4.0f), 16.0f, solid, solid);
    const float fadeLimit = fullWidthFade ? width - 88.0f : 116.0f;
    const float fadeWidth = std::max(0.0f, std::min(fadeLimit, width - 88.0f));
    if (fadeWidth > 0.0f) quad(x + 88.0f, stripY, fadeWidth, 16.0f, solid, clear);

    float size = textSize;
    const float maxTextWidth = std::max(8.0f, width - 18.0f);
    const float measured = textWidth(label, size);
    if (measured > maxTextWidth && measured > 0.0f)
        size = std::max(9.0f, std::floor(size * maxTextWidth / measured));
    // The baseline of the uppercase glyph sits on the strip's vertical centre line.
    textCentred(label, x + 9.0f, y + 24.0f - baselineFromCentre(size), true, alpha, size, false);
}

void MenuPainter::rowBar(float x, float y, const std::string& label, float alpha, bool highlight, float shade, float cap) {
    const float a = std::min(alpha, cap);
    // Keyboard cursor: the cyan the game lights pressed controls with (tex2d colour 0xEBFF4B, A B G R:
    // R 0x4B, G 0xFF, B 0xEB - Part 4 1174.45 s, the tapped Back bar)
    const float r = highlight ? 0x4B / 255.0f : shade, g = highlight ? 1 : shade, b = highlight ? 0xEB / 255.0f : shade;
    const float solid[4] = {r, g, b, a}, clear[4] = {r, g, b, 0};
    // Same segmented treatment as the section heading: thin start mark, 2-unit gap,
    // solid continuation, then a long fade. The text is drawn last, over every strip segment.
    quad(x, y, 2, 24, solid, solid);
    quad(x + 4, y, 84, 24, solid, solid);
    quad(x + 88, y, 135, 24, solid, clear);
    textCentred(label, x + 8, y + 12, true, alpha, 14, false);
}

void MenuPainter::button(float x, float y, int word, const std::string& label, bool selected, float alpha, bool highlight,
                          bool verticalGradient) {
    // Options controls use the same pair as the main plates, scaled to their 112 x 40 footprint.
    // Keep the original segmented drawing as the fallback when the optional HD pair is absent.
    bool hasHdButton = false;
#if defined(SDL_PLATFORM_WINDOWS)
    hasHdButton = imageButtonPair("button_normal_exe", "button_active_exe", x, y, 112, 40,
                                  selected || highlight, alpha);
#else
    hasHdButton = imageButton("button", x, y, 112, 40, selected || highlight, alpha, 1.0f, true);
#endif
    if (!hasHdButton) {
        // Base: left cap, 14 slices, right cap
        piece(x + 4, y, 0, 184, 24, 40, alpha);
        for (int k = 0; k < 14; ++k) piece(x + 28 + 4 * k, y, 28, 184, 4, 40, alpha);
        piece(x + 84, y, 28, 184, 24, 40, alpha);
        // Face: normal or selected strip
        const float r = highlight ? 0x4B / 255.0f : 1, b = highlight ? 0xEB / 255.0f : 1;
        piece(x, y + 4, 996, selected ? 932.0f : 900.0f, 16, 32, alpha, r, 1, b);
        for (int k = 0; k < 20; ++k) piece(x + 16 + 4 * k, y + 4, selected ? 120.0f : 76.0f, 188, 4, 32, alpha, r, 1, b);
        piece(x + 96, y + 4, selected ? 124.0f : 80.0f, 188, 16, 32, alpha, r, 1, b);
    }
    if (word >= 0) {
        piece(x + 10, y + 8, float(word % 5) * 88, 512 + float(word / 5) * 24, 88, 24, alpha);
    } else if (!label.empty()) { // our labels: the game's font, centred on the face
        // (13, smaller to fit the face's 84: a long value - a fan translation's name - inside its button, #19)
        const float wide = textWidth(label, 13), size = wide > 84 ? std::max(8.0f, std::floor(13.0f * 84 / wide)) : 13.0f;
        // The original's words stay white with a black outline, also on a selected cyan face.
        textCentred(label, x + 56 - textWidth(label, size) / 2, y + 20, false, alpha, size, verticalGradient);
    }
}

void MenuPainter::plate(float x, float y, int icon, int word, bool selected, float alpha, bool dimmed,
                        const std::string& text, bool gradientText) {
    const float a = dimmed ? alpha * 0.45f : alpha;
    // Main menu / camp / shop / confirmation plates: 136 x 40.
    // Icons and labels remain independent overlays, just as on the original segmented plate.
    if (!imageButton("button", x, y, 136, 40, selected, a)) {
        piece(x, y, 0, 184, 24, 40, a);
        for (int k = 0; k < 21; ++k) piece(x + 24 + 4 * k, y, 28, 184, 4, 40, a);
        piece(x + 108, y, 28, 184, 24, 40, a);
        piece(x + 28, y, selected ? 96.0f : 52.0f, 184, 24, 40, a);
        for (int k = 0; k < 17; ++k) piece(x + 52 + 4 * k, y, selected ? 120.0f : 76.0f, 184, 4, 40, a);
        piece(x + 120, y, selected ? 124.0f : 80.0f, 184, 16, 40, a);
    }
    if (icon >= 0) piece(x + 8, y + 4, float(icon % 16) * 32, 376 + float(icon / 16) * 32, 32, 32, a);
    if (word >= 0) piece(x + 40, y + 8, float(word % 5) * 88, 512 + float(word / 5) * 24, 88, 24, a);
    else if (!text.empty()) {
        float size = 15;
        float wide = textWidth(text, size);
        if (gradientText && wide > 88) size = std::max(8.0f, std::floor(size * 88 / wide));
        wide = textWidth(text, size);
        // Align the capital glyph's midpoint with the light/dark seam across the oval face.
        textCentred(text, x + 40 + (88 - wide) / 2, y + 17, false, a, size, gradientText);
    }
}

bool MenuPainter::imageButton(const std::string& directory, const std::string& stem,
                              float x, float y, float w, float h, bool active, float alpha, float tint,
                              bool mirrorRightHalf) {
    return imageButtonPair(directory, stem + "_normal", stem + "_active", x, y, w, h,
                           active, alpha, tint, mirrorRightHalf);
}

bool MenuPainter::imageButton(const std::string& stem, float x, float y, float w, float h,
                              bool active, float alpha, float tint, bool mirrorRightHalf) {
    return imageButton(hdDirectory_, stem, x, y, w, h, active, alpha, tint, mirrorRightHalf);
}

bool MenuPainter::imageButtonPair(const std::string& normalName, const std::string& activeName,
                                  float x, float y, float w, float h, bool active, float alpha, float tint,
                                  bool mirrorRightHalf) {
    return imageButtonPair(hdDirectory_, normalName, activeName, x, y, w, h,
                           active, alpha, tint, mirrorRightHalf);
}

bool MenuPainter::imageButtonPair(const std::string& directory, const std::string& normalName,
                                  const std::string& activeName, float x, float y, float w, float h,
                                  bool active, float alpha, float tint, bool mirrorRightHalf) {
    // HD button images are optional replacements only. When HD Textures is off,
    // return false so the caller draws its original window-atlas button instead.
    if (!r_ || !hdTexturesEnabled_ || directory.empty() || normalName.empty() || activeName.empty() ||
        alpha <= 0.001f || w <= 0.0f || h <= 0.0f)
        return false;

    std::string dir = directory;
    if (dir.back() != '/' && dir.back() != '\\') dir.push_back('/');
    const std::string key = dir + normalName + "|" + activeName +
                            (mirrorRightHalf ? "|mirror-right-half" : "|original");
    ImageButtonPair& pair = imageButtons_[key];
    if (!pair.tried) {
        pair.tried = true;
        Image normal, highlighted;
        std::string why;
        const bool gotNormal = loadNamedHdImage(dir, normalName, normal, &why, false);
        const bool gotActive = gotNormal && loadNamedHdImage(dir, activeName, highlighted, &why, false);
        if (!gotNormal || !gotActive) {
            SDL_Log("button pair: expected %s and %s PNG/DDS images in %s",
                    normalName.c_str(), activeName.c_str(), dir.c_str());
            return false;
        }
        // The EXE Options controls can opt in to building a symmetric button from
        // the source's right half. Game/menu buttons keep the original HD artwork.
        if (mirrorRightHalf && (normal.width != highlighted.width || normal.height != highlighted.height)) {
            SDL_Log("button pair: %s (%dx%d) and %s (%dx%d) must have matching dimensions",
                    normalName.c_str(), normal.width, normal.height,
                    activeName.c_str(), highlighted.width, highlighted.height);
            return false;
        }
        auto mirrorRightSide = [](Image& image) {
            if (image.width < 2 || image.height < 1) return false;
            const size_t rowBytes = size_t(image.width) * 4u;
            if (image.rgba.size() != rowBytes * size_t(image.height)) return false;
            const int half = image.width / 2;
            for (int y = 0; y < image.height; ++y) {
                uint8_t* row = image.rgba.data() + size_t(y) * rowBytes;
                for (int x = 0; x < half; ++x) {
                    const size_t dst = size_t(x) * 4u;
                    const size_t src = size_t(image.width - 1 - x) * 4u;
                    std::copy_n(row + src, 4, row + dst);
                }
            }
            return true;
        };
        if (mirrorRightHalf && (!mirrorRightSide(normal) || !mirrorRightSide(highlighted))) {
            SDL_Log("button pair: invalid RGBA image data for %s / %s",
                    normalName.c_str(), activeName.c_str());
            return false;
        }
        pair.states[0] = r_->upload(normal);
        pair.states[1] = r_->upload(highlighted);
        if (!pair.states[0].id || !pair.states[1].id) {
            r_->destroy(pair.states[0]);
            r_->destroy(pair.states[1]);
            return false;
        }
    }

    const Texture& tex = pair.states[active ? 1 : 0];
    if (!tex.id) return false;
    r_->drawQuad(tex, X(x) * kScale, Y(y) * kScale, w * K() * kScale, h * K() * kScale,
                 tint, tint, tint, alpha);
    return true;
}

void MenuPainter::gauge(float x, float y, int value, float alpha, bool active, float fillTo) {
    value = std::clamp(value, 0, 100);
    // ComUty_SideGuageDraw (Omega's sheet): the left cap 0x68 at x, the track 0x6a 24 times from
    // x + 20, 8 apart, the right cap 0x69 at x + 212, "Min" (0x6d) at (x - 1, y - 13), "Max" (0x6c) at
    // (x + 193, y - 13), the knob 0x6b at y - 16. (CR1's numbers had drawn the "Options" title (103)
    // as the left cap.)
    picture(104, x, y, alpha);
    for (int k = 0; k < 24; ++k) picture(106, x + 20 + 8 * k, y, alpha);
    picture(105, x + 212, y, alpha);
    picture(109, x - 1, y - 13, alpha);
    picture(108, x + 193, y - 13, alpha);
    // The fill (0xFFFF0000: tex2d's A B G R - blue, as Omega's Part 8 4927.3 s shows) up to the knob at 235 + value x 2.03 (SideGuageInit; menus
    // place gauges at x 224, so it is x + 11 + ...)
    // The knob jumps to the value; the fill eases there (SideGuageDraw: 10 frames from the old knob, #17). The
    // Vita's (_ComUty_SideGuageDraw's fourth argument, OptionPut's cursor gauge) fills light cyan, 0xffffff80
    const float knob = x + 11 + std::floor(value * 2.03f);
    const float fill = (fillTo < 0 ? knob : x + 11 + std::floor(std::clamp(fillTo, 0.0f, 100.0f) * 2.03f)) - (x + 14);
    const float colour[4] = {active ? 0x80 / 255.0f : 0, active ? 1.0f : 0, 1, alpha};
    if (fill > 0) {
        quad(x + 13, y + 6, 1, 2, colour, colour);
        quad(x + 14, y + 5, fill, 4, colour, colour);
    }
    const short* p = kMenuPicture[107]; // (the knob as it is: no build lights it - 3.1.0 49482, the Vita's 76193)
    piece(knob, y - 16, p[0], p[1], p[2], p[3], alpha);
}

void MenuPainter::arrowTriangle(float x, float y, float w, float h, bool pointsRight, float alpha) {
    if (!r_ || alpha <= 0.001f) return;
    const float tipX = pointsRight ? x + w : x;
    const float baseX = pointsRight ? x : x + w;
    const float tipY = y + h * 0.5f;
    const float xy[8] = {
        X(tipX) * kScale, Y(tipY) * kScale,
        X(baseX) * kScale, Y(pointsRight ? y + h : y) * kScale,
        X(baseX) * kScale, Y(pointsRight ? y : y + h) * kScale,
        X(tipX) * kScale, Y(tipY) * kScale,
    };
    // One physical output pixel: expand the triangle around its centroid by 1 px of inradius.
    const float cx = (xy[0] + xy[2] + xy[4]) / 3.0f;
    const float cy = (xy[1] + xy[3] + xy[5]) / 3.0f;
    const float ab = std::hypot(xy[2] - xy[0], xy[3] - xy[1]);
    const float bc = std::hypot(xy[4] - xy[2], xy[5] - xy[3]);
    const float ca = std::hypot(xy[0] - xy[4], xy[1] - xy[5]);
    const float area = std::fabs((xy[2] - xy[0]) * (xy[5] - xy[1]) -
                                 (xy[3] - xy[1]) * (xy[4] - xy[0])) * 0.5f;
    const float inradius = area > 0.0f ? 2.0f * area / (ab + bc + ca) : 1.0f;
    const float expand = (inradius + 1.0f) / inradius;
    float outline[8];
    for (int i = 0; i < 3; ++i) {
        outline[i * 2] = cx + (xy[i * 2] - cx) * expand;
        outline[i * 2 + 1] = cy + (xy[i * 2 + 1] - cy) * expand;
    }
    outline[6] = outline[0];
    outline[7] = outline[1];
    r_->fillQuad(outline, 1, 1, 1, alpha); // white 1-pixel outer stroke
    r_->fillQuad(xy, 0, 0, 0, alpha);     // black triangle face
}

void MenuPainter::pickerArrows(float leftX, float rightX, float y, float size, int bob, float alpha) {
    // ComUty_CmdBack's original motion: both arrows slide inward by 0..5 pixels and back.
    bob = std::clamp(bob, 0, 5);
    arrowTriangle(leftX + float(bob), y, size, size, false, alpha);
    arrowTriangle(rightX - float(bob), y, size, size, true, alpha);
}

void MenuPainter::buttonPrompt(float x, float y, float size, bool secondary, float alpha) {
    promptButton(x, y, size, secondary, alpha);
}

void MenuPainter::crossButton(float x, float y, float size, float alpha) {
    promptButton(x, y, size, false, alpha);
}

void MenuPainter::promptButton(float x, float y, float size, bool secondary, float alpha) {
    if (!r_ || alpha <= 0.001f || size <= 0.0f) return;
    constexpr int kSupersample = 8;
    constexpr int kPadPixels = 2;
    constexpr int kSamplesPerPixel = kSupersample * kSupersample;
    const size_t variant = secondary ? 1u : 0u;
    Texture& cachedTexture = promptButtonTex_[variant];
    int& cachedCorePixels = promptButtonTexCorePixels_[variant];
    bool& cachedXbox = promptButtonTexXbox_[variant];
    const float outputScale = r_->pixelScale() * K();
    const int corePixels = std::max(8, int(std::ceil(size * kScale * outputScale)));
    if (!cachedTexture.id || cachedCorePixels != corePixels || cachedXbox != xboxPrompts_) {
        r_->destroy(cachedTexture);
        cachedCorePixels = 0;
        Image high;
        high.width = (corePixels + 2 * kPadPixels) * kSupersample;
        high.height = high.width;
        high.rgba.resize(size_t(high.width) * size_t(high.height) * 4, 0);
        const float centre = float(corePixels) * 0.5f + float(kPadPixels);
        const float radius = float(corePixels) * 0.48f;
        const float endOffset = radius * 0.46f;
        const float halfStroke = radius * 0.1125f;
        const float ax0 = centre - endOffset, ay0 = centre - endOffset;
        const float ax1 = centre + endOffset, ay1 = centre + endOffset;
        const float bx0 = centre - endOffset, by0 = centre + endOffset;
        const float bx1 = centre + endOffset, by1 = centre - endOffset;
        auto distanceToSegmentSquared = [](float px, float py, float x0, float y0, float x1, float y1) {
            const float dx = x1 - x0, dy = y1 - y0;
            const float lengthSquared = dx * dx + dy * dy;
            const float t = lengthSquared > 0.0f
                ? std::clamp(((px - x0) * dx + (py - y0) * dy) / lengthSquared, 0.0f, 1.0f)
                : 0.0f;
            const float ex = px - (x0 + t * dx), ey = py - (y0 + t * dy);
            return ex * ex + ey * ey;
        };
        auto line = [&](float px, float py, float x0, float y0, float x1, float y1) {
            return distanceToSegmentSquared(px, py, x0, y0, x1, y1) <= halfStroke * halfStroke;
        };
        auto cubicLine = [&](float px, float py,
                             float x0, float y0, float cx0, float cy0,
                             float cx1, float cy1, float x1, float y1) {
            constexpr int kCurveSegments = 16;
            float previousX = x0, previousY = y0;
            for (int segment = 1; segment <= kCurveSegments; ++segment) {
                const float t = float(segment) / float(kCurveSegments);
                const float u = 1.0f - t;
                const float nextX = u * u * u * x0 + 3.0f * u * u * t * cx0 +
                                    3.0f * u * t * t * cx1 + t * t * t * x1;
                const float nextY = u * u * u * y0 + 3.0f * u * u * t * cy0 +
                                    3.0f * u * t * t * cy1 + t * t * t * y1;
                if (line(px, py, previousX, previousY, nextX, nextY)) return true;
                previousX = nextX;
                previousY = nextY;
            }
            return false;
        };
        // The same round face is used in every layout. Colour the glyph, not the dark button face:
    // PlayStation X: pale violet, O: red; Xbox A: green, B: red.
    uint8_t glyphRed = 0, glyphGreen = 0, glyphBlue = 0;
    if (xboxPrompts_) {
        if (secondary) { // Xbox B
            glyphRed = 0xE5; glyphGreen = 0x45; glyphBlue = 0x45;
        } else { // Xbox A
            glyphRed = 0x80; glyphGreen = 0xC3; glyphBlue = 0x42;
        }
    } else {
        if (secondary) { // PlayStation O
            glyphRed = 0xE5; glyphGreen = 0x39; glyphBlue = 0x35;
        } else { // PlayStation X
            glyphRed = 0xB8; glyphGreen = 0xBC; glyphBlue = 0xF2;
        }
    }
        for (int sy = 0; sy < high.height; ++sy) {
            const float py = (float(sy) + 0.5f) / float(kSupersample);
            for (int sx = 0; sx < high.width; ++sx) {
                const float px = (float(sx) + 0.5f) / float(kSupersample);
                const float dx = px - centre, dy = py - centre;
                if (dx * dx + dy * dy > radius * radius) continue;
                bool onGlyph = false;
                if (!xboxPrompts_ && !secondary) {
                    onGlyph = line(px, py, ax0, ay0, ax1, ay1) ||
                              line(px, py, bx0, by0, bx1, by1);
                } else if (!xboxPrompts_ && secondary) {
                    const float ringRadius = radius * 0.55f;
                    onGlyph = std::fabs(std::sqrt(dx * dx + dy * dy) - ringRadius) <= radius * 0.075f;
                } else if (xboxPrompts_ && !secondary) {
                    const float topY = centre - radius * 0.50f;
                    const float bottomY = centre + radius * 0.46f;
                    const float halfWidth = radius * 0.40f;
                    const float barY = centre + radius * 0.10f;
                    onGlyph =
                        line(px, py, centre - halfWidth, bottomY, centre, topY) ||
                        line(px, py, centre, topY, centre + halfWidth, bottomY) ||
                        line(px, py, centre - halfWidth * 0.56f, barY,
                                  centre + halfWidth * 0.56f, barY);
                } else {
                    const float leftX = centre - radius * 0.34f;
                    const float innerX = centre + radius * 0.035f;
                    const float upperRightX = centre + radius * 0.39f;
                    const float lowerRightX = centre + radius * 0.42f;
                    const float topY = centre - radius * 0.52f;
                    const float middleY = centre;
                    const float bottomY = centre + radius * 0.52f;
                    // A straight stem and two smooth bowls. The cubic curves remove the
                    // flat, kinked shoulders from the first vector version of B.
                    onGlyph =
                        line(px, py, leftX, topY, leftX, bottomY) ||
                        line(px, py, leftX, topY, innerX, topY) ||
                        cubicLine(px, py, innerX, topY,
                                  upperRightX, topY + radius * 0.015f,
                                  upperRightX, middleY - radius * 0.025f,
                                  innerX, middleY) ||
                        line(px, py, leftX, middleY, innerX, middleY) ||
                        cubicLine(px, py, innerX, middleY,
                                  lowerRightX, middleY + radius * 0.025f,
                                  lowerRightX, bottomY - radius * 0.015f,
                                  innerX, bottomY) ||
                        line(px, py, leftX, bottomY, innerX, bottomY);
                }
                // White outline is on the outside of the black circular button face,
                // not around the coloured X / O / A / B glyph.
                const bool onButtonOutline = std::sqrt(dx * dx + dy * dy) >= radius - 1.0f;
                uint8_t* pixel = high.rgba.data() +
                    (size_t(sy) * size_t(high.width) + size_t(sx)) * 4;
                pixel[0] = onButtonOutline ? 255 : (onGlyph ? glyphRed : 0);
                pixel[1] = onButtonOutline ? 255 : (onGlyph ? glyphGreen : 0);
                pixel[2] = onButtonOutline ? 255 : (onGlyph ? glyphBlue : 0);
                pixel[3] = 255;
            }
        }
        Image icon;
        icon.width = corePixels + 2 * kPadPixels;
        icon.height = icon.width;
        icon.rgba.resize(size_t(icon.width) * size_t(icon.height) * 4, 0);
        for (int oy = 0; oy < icon.height; ++oy) {
            for (int ox = 0; ox < icon.width; ++ox) {
                int covered = 0, red = 0, green = 0, blue = 0;
                for (int yy = 0; yy < kSupersample; ++yy) {
                    for (int xx = 0; xx < kSupersample; ++xx) {
                        const int hx = ox * kSupersample + xx, hy = oy * kSupersample + yy;
                        const uint8_t* sample = high.rgba.data() +
                            (size_t(hy) * size_t(high.width) + size_t(hx)) * 4;
                        if (sample[3]) {
                            ++covered;
                            red += sample[0];
                            green += sample[1];
                            blue += sample[2];
                        }
                    }
                }
                uint8_t* pixel = icon.rgba.data() + (size_t(oy) * size_t(icon.width) + size_t(ox)) * 4;
                pixel[3] = uint8_t((covered * 255 + kSamplesPerPixel / 2) / kSamplesPerPixel);
                if (covered) {
                    pixel[0] = uint8_t((red + covered / 2) / covered);
                    pixel[1] = uint8_t((green + covered / 2) / covered);
                    pixel[2] = uint8_t((blue + covered / 2) / covered);
                }
            }
        }
        cachedTexture = r_->upload(icon);
        if (!cachedTexture.id) return;
        cachedCorePixels = corePixels;
        cachedXbox = xboxPrompts_;
    }
    const float padMenu = float(kPadPixels) / (r_->pixelScale() * K() * kScale);
    r_->drawQuad(cachedTexture, X(x - padMenu) * kScale, Y(y - padMenu) * kScale,
                 (size + 2.0f * padMenu) * K() * kScale,
                 (size + 2.0f * padMenu) * K() * kScale, 1, 1, 1, alpha);
}

void MenuPainter::backButton(float x, float y, int pressed, int bob, float alpha, const std::string& label) {
    const float cyan[4] = {0x4B / 255.0f, 1, 0xEB / 255.0f, alpha}; // (tex2d's 0xEBFF4B is A B G R: cyan)
    const float white[4] = {1, 1, 1, alpha};
    // ComUty_CmdBack mode 2: the left arrow's box (24..51, faded in over 0..24), Back (56..176), the
    // right arrow's box (181..208, fading out to 232); the arrows bob inward (0..5). The part held
    // tints cyan - 1 Back, 2 the right arrow's box, 3 the left's (with their fades)
    const float* c = pressed == 1 ? cyan : white;
    const float* l = pressed == 3 ? cyan : white;
    const float* r = pressed == 2 ? cyan : white;
    const float clearL[4] = {l[0], l[1], l[2], 0}, clearR[4] = {r[0], r[1], r[2], 0};
    quad(x, y, 24, 24, clearL, l);
    quad(x + 24, y, 27, 24, l, l);
    quad(x + 56, y, 120, 24, c, c);
    quad(x + 181, y, 27, 24, r, r);
    quad(x + 208, y, 24, 24, r, clearR);
    // Arrows are vector triangles, so their edges are resolved at the current output scale.
    arrowTriangle(x + 24 + bob, y + 4, 16, 16, false, alpha);
    arrowTriangle(x + 197 - bob, y + 4, 16, 16, true, alpha);

    // The center face, round X gamepad button and lettering use the active render scale.
    constexpr float glyphWidth = 18.0f, gap = 5.0f, labelMaxWidth = 92.0f;
    float size = 14.0f;
    float width = textWidth(label, size);
    if (width > labelMaxWidth) size = std::max(8.0f, std::floor(size * labelMaxWidth / width));
    width = textWidth(label, size);
    const float total = glyphWidth + (label.empty() ? 0.0f : gap) + width;
    const float start = x + 56.0f + (120.0f - total) / 2.0f;
    crossButton(start + 1.0f, y + 4.0f, 16.0f, alpha);

    if (!label.empty()) {
        // Match the original button's plain black lettering; no menu outline or gradient.
        const bool savedOutline = outline_;
        const bool savedCleanOutline = cleanOutline_;
        outline_ = false;
        cleanOutline_ = true;
        textCentred(label, start + glyphWidth + gap, y + 12, true, alpha, size, false);
        outline_ = savedOutline;
        cleanOutline_ = savedCleanOutline;
    }
}

void MenuPainter::backBar(float x, float y, bool pressed, float alpha, const std::string& label) {
    const float cyan[4] = {0x4B / 255.0f, 1, 0xEB / 255.0f, alpha}; // (tex2d's 0xEBFF4B is A B G R: cyan)
    const float white[4] = {1, 1, 1, alpha};
    const float* c = pressed ? cyan : white;
    const float clear[4] = {c[0], c[1], c[2], 0};
    quad(x, y, 24, 24, clear, c);
    quad(x + 24, y, 184, 24, c, c);
    quad(x + 208, y, 24, 24, c, clear);

    const float arrowWidth = 20.0f, gap = 5.0f, maxLabelWidth = 76.0f;
    float size = 14.0f;
    float labelWidth = textWidth(label, size);
    if (labelWidth > maxLabelWidth)
        size = std::max(10.0f, std::floor(size * maxLabelWidth / labelWidth));
    labelWidth = textWidth(label, size);
    const float totalWidth = arrowWidth + (label.empty() ? 0.0f : gap) + labelWidth;
    const float ax = x + (232.0f - totalWidth) * 0.5f;
    crossButton(ax + 2.0f, y + 4.0f, 16.0f, alpha);
    if (!label.empty()) {
        const bool savedOutline = outline_, savedCleanOutline = cleanOutline_;
        outline_ = false;
        cleanOutline_ = true;
        textCentred(label, ax + arrowWidth + gap, y + 12, true, alpha, size, false);
        outline_ = savedOutline;
        cleanOutline_ = savedCleanOutline;
    }
}

void MenuPainter::backOkBar(float x, float y, int pressed, float alpha, const std::string& label, const std::string& okLabel) {
    const float cyan[4] = {0x4B / 255.0f, 1, 0xEB / 255.0f, alpha}; // (tex2d's 0xEBFF4B is A B G R: cyan)
    const float white[4] = {1, 1, 1, alpha};
    const float* b = pressed == 1 ? cyan : white;
    const float* o = pressed == 5 ? cyan : white;
    const float clearB[4] = {b[0], b[1], b[2], 0}, clearO[4] = {o[0], o[1], o[2], 0};
    quad(x, y, 24, 24, clearB, b);
    quad(x + 24, y, 90, 24, b, b);
    quad(x + 118, y, 90, 24, o, o);
    quad(x + 208, y, 24, 24, o, clearO);
    constexpr float arrowWidth = 18.0f, gap = 5.0f, maxLabelWidth = 54.0f;
    float size = 14.0f;
    float labelWidth = textWidth(label, size);
    if (labelWidth > maxLabelWidth)
        size = std::max(9.0f, std::floor(size * maxLabelWidth / labelWidth));
    labelWidth = textWidth(label, size);
    const float total = arrowWidth + gap + labelWidth;
    const float start = x + 24.0f + (90.0f - total) * 0.5f;
    crossButton(start + 1.0f, y + 4.0f, 16.0f, alpha);
    const bool savedOutline = outline_, savedCleanOutline = cleanOutline_;
    outline_ = false;
    cleanOutline_ = true;
    textCentred(label, start + arrowWidth + gap, y + 12, true, alpha, size, false);
    textCentred(okLabel, x + 126.0f + (64.0f - textWidth(okLabel, 14.0f)) * 0.5f, y + 12,
                true, alpha, 14.0f, false);
    outline_ = savedOutline;
    cleanOutline_ = savedCleanOutline;
}

void MenuPainter::digit(int d, float x, float y, float alpha) {
    if (d < 0) picture(66, x, y, alpha); // "/"
    else piece(x, y, float(d % 10) * 14, 0, 14, 14, alpha);
}

} // namespace cr
