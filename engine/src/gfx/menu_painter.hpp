#pragma once
// The original game's menu pieces (ComUty_* / MuCom*), drawn as the binary draws them: in the
// menus' 512x384 space, doubled onto the 1024x768 screen, from window_hd.mct (Tex2d slot 44,
// its coordinates doubled too) and plain colour (slot 45). Text uses the font the game's text
// uses (gfx/font.hpp) at its size: 14 menu units.

#include <array>
#include <cstdint>
#include <map>
#include <string>

#include "gfx/renderer.hpp"

namespace cr {

class Font;

class MenuPainter {
public:
    void begin(Renderer& r, const Texture& sheet, const Font* font, bool cleanOutline,
               const std::string& hdDirectory = std::string(), bool hdTexturesEnabled = false) {
        r_ = &r;
        sheet_ = &sheet;
        font_ = font;
        cleanOutline_ = cleanOutline;
        hdDirectory_ = hdDirectory;
        hdTexturesEnabled_ = hdTexturesEnabled;
    }
    // Temporarily select another loaded font for a specific overlay (e.g. battle damage).
    void setFont(const Font* font) { font_ = font; }
    void setXboxPrompts(bool enabled) { xboxPrompts_ = enabled; }
    // Draw the layout's primary / secondary face button: PS X / O or Xbox A / B.
    void buttonPrompt(float x, float y, float size, bool secondary, float alpha = 1);
    void release(Renderer& r); // the cached text
    // Retry only previously missing face-board HD files when their screen is opened again.
    void retryMissingFaceBoardAssets();
    // Everything drawn after this is scaled by k about (x, y) (our denser Options pages draw
    // the game's controls at 85%); k = 1 turns it off
    void setScale(float x, float y, float k) { sx_ = x; sy_ = y; k_ = k; }
    // Moves what's drawn by (dx, dy) menu units (the iPhone layout's corner offsets)
    void setOffset(float dx, float dy) { dx_ = dx; dy_ = dy; }
    // Outside all that: the whole menu scaled by k and moved to (x, y) (fitting the iPad's 512 x 384
    // menus into the iPhone layout's screen)
    void setFit(float x, float y, float k) { fx_ = x; fy_ = y; fk_ = k; }
    // Cuts what's drawn after this to menu rows y0..y1 (MuScrList_Draw's masks over a scrolled
    // list); clearClip ends it
    void setClip(float y0, float y1) {
        if (r_) r_->setClipY(Y(y0) * 2.0f, Y(y1) * 2.0f);
    }
    void clearClip() {
        if (r_) r_->clearClipY();
    }

    // A piece of window_hd at (x, y): its sheet rectangle in menu units (u, v, w, h)
    void piece(float x, float y, float u, float v, float w, float h, float alpha = 1, float r = 1, float g = 1, float b = 1);
    // ... drawn w x h (tex2d_add's own size: the battle HUD's stretched strips)
    void pieceTo(float x, float y, float w, float h, float u, float v, float uw, float vh, float alpha = 1, float r = 1,
                 float g = 1, float b = 1);
    // A whole texture (another MuTex sheet) drawn w x h at (x, y)
    // Draw a standalone named HD icon as a whole image; only its aspect ratio is validated.
    bool namedIcon(const std::string& name, float x, float y, float w, float h,
                   float expectedAspect, float alpha = 1);
    // Draw the same named HD icon in raw renderer coordinates (the field's projected NPC prompts).
    bool namedIconScreen(const std::string& name, float x, float y, float w, float h,
                         float sourceWidth, float sourceHeight, float alpha = 1);
    bool atlasIconScreenPiece(const std::string& name, float x, float y, float w, float h,
                              float atlasWidth, float atlasHeight, float u, float v,
                              float sourceWidth, float sourceHeight, float alpha = 1);
    void image(const Texture& tex, float x, float y, float w, float h, float alpha = 1);
    // A w x h piece of another texture, in its own (logical) pixels, at (x, y)
    void imagePiece(const Texture& tex, float x, float y, float u, float v, float w, float h, float alpha = 1);
    // ... the texture's (u, v, uw, vh) drawn w x h menu units (a sheet with more pixels than units)
    void imagePieceTo(const Texture& tex, float x, float y, float w, float h, float u, float v, float uw, float vh,
                      float alpha = 1, float r = 1, float g = 1, float b = 1);
    // Sheet-0 picture `pict` (kMenuPicture) at (x, y) (MuComPictDraw)
    void picture(int pict, float x, float y, float alpha = 1);
    // ... stretched to w x h
    void stretch(int pict, float x, float y, float w, float h, float alpha = 1);
    // Plain colour quad, colours per left / right edge (tex2d_add4 on slot 45)
    void quad(float x, float y, float w, float h, const float* left, const float* right);
    // Cached, antialiased translucent black circle used by the battle results overlay.
    void disc(float x, float y, float diameter, float alpha = 1);
    // Antialiased, sharp-corner down-arrow and underline; fractional position spans five source poses (0..4).
    void scrollDownMarker(float x, float y, float frame, float alpha = 1);
    // ... a parallelogram: the bottom edge (x, y + h)..(x + w, y + h), the top `lean` to the right
    // (tex2d_add4's four corners: the battle's HP / MP bars)
    void slant(float x, float y, float w, float h, float lean, const float* left, const float* right);
    // The menu font's size, which `size` 14 stands for: _MuComFontFromIdRegist /
    // _MuComFontWindowFromIdRegist / _MuComFontChangeTex - 14, or 3.1.0's 13 for English,
    // French, German and Spanish
    void setMenuFont(float size) { menuFont_ = size; }
    float menuSize(float size) const { return size == 14 ? menuFont_ : size; }
    // drawfont_l / drawfont_center: every string drawn 8 times a unit off (+-1, +-1) in the opposite
    // colour - white text edged black, black text edged white - then itself. drawfont_btl (the battle
    // banner) and drawfont_text (messages) draw it plain: setOutline(false) around those
    void setOutline(bool on) { outline_ = on; }
    void setCleanOutline(bool on) { cleanOutline_ = on; }
    // Text with its top-left at (x, y), 14 units high; dark = black (style 1), else white
    void text(const std::string& s, float x, float y, bool dark, float alpha = 1, float size = 14,
              bool verticalGradient = false, bool darkGradient = false, bool noOutline = false, float letterSpacing = 0,
              bool scenarioVerticalGradient = false);
    float textWidth(const std::string& s, float size = 14, float letterSpacing = 0);
    // Vertical offset from a centred line box to the actual font baseline, in menu units.
    float baselineFromCentre(float size = 14) const;
    // First visible glyph's ink-centre offset from the line-box centre, in menu units.
    float glyphInkCentreFromCentre(const std::string& sample, float size) const;
    // ... in a colour (MuComFontPlateDisp's colours: the plates' yellow, grey)
    void textTint(const std::string& s, float x, float y, float r, float g, float b, float alpha = 1, float size = 14,
                  bool verticalGradient = false);
    // As above, with the glyph box centred vertically on y.
    void textTintCentred(const std::string& s, float x, float y, float r, float g, float b, float alpha = 1, float size = 14,
                         bool verticalGradient = false);
    // A centred glyph with independent top / bottom RGB colours and the usual black outline.
    // Used by battle damage digits to preserve the atlas's four coloured gradient styles.
    void textGradientCentred(const std::string& s, float x, float y,
                             const float* top, const float* bottom, float alpha = 1, float size = 14);
    // Text whose line box is centred on y (labels in bars and on buttons: this font's box is
    // taller than the iOS system font's, so a fixed top offset would sit low)
    void textCentred(const std::string& s, float x, float y, bool dark, float alpha = 1, float size = 14,
                     bool verticalGradient = false, bool darkGradient = false, bool noOutline = false,
                     float letterSpacing = 0, bool scenarioVerticalGradient = false);

    // Rebuild a window_hd section's fading white strip and draw its label with the selected font.
    void headingStrip(float x, float y, const std::string& label, float alpha = 1, float width = 216, float textSize = 20, float textOffset = 20, bool fullWidthFade = false);
    // ComUty_OptCategoryDraw: a 24-tall white bar (100 solid, 123 fading out, alpha up to
    // 0xB3) with the label in black at (x + 8, y + 5). `highlight` tints the bar (keyboard
    // cursor - an addition: the original is touch-only)
    // (shade: the bar's white - the Vita's 0xc8 grey off the cursor row; cap: its alpha at most - 0xb3, the Vita's 0xd2)
    void rowBar(float x, float y, const std::string& label, float alpha, bool highlight, float shade = 1, float cap = 179.0f / 255.0f);
    // ComUty_CmdBottom: a button at (x, y), 104 x 40 base, 112 x 32 face; the label is word
    // picture `word` (5 x 88 x 24 grid at (0, 512)) or, when word < 0, `text`
    void button(float x, float y, int word, const std::string& text, bool selected, float alpha, bool highlight,
                bool verticalGradient = false);
    // __ComUty_CmdBottom (ComUty_ChoicePlateDraw, the title menu): a 132-wide plate at (x, y),
    // a 32 x 32 icon (kanIconNoTbl - 1; 16 per row from (0, 376)) and word picture `word`
    // (no word picture for it: `text` instead)
    void plate(float x, float y, int icon, int word, bool selected, float alpha, bool dimmed,
               const std::string& text = std::string(), bool gradientText = false);
    // Draw one state of a ready-made button pair from textures/hd/<stem>_normal.(dds|png)
    // and <stem>_active.(dds|png). The background is the only thing drawn: callers render
    // localized labels / icons over it. Any target size is accepted, so matching pairs can be
    // reused by different menus (e.g. "button", "button_small", "button_wide").
    bool imageButton(const std::string& directory, const std::string& stem,
                     float x, float y, float w, float h, bool active, float alpha = 1, float tint = 1,
                     bool mirrorRightHalf = false);
    // A named pair whose normal/active files do not share the usual "_normal"/"_active" suffix pattern.
    // Used by wide target plates: button_wide + button_active_wide.
    bool imageButtonPair(const std::string& directory, const std::string& normalName, const std::string& activeName,
                         float x, float y, float w, float h, bool active, float alpha = 1, float tint = 1,
                         bool mirrorRightHalf = false);
    // The painter's current HD folder, set by begin().
    bool imageButton(const std::string& stem, float x, float y, float w, float h, bool active,
                     float alpha = 1, float tint = 1, bool mirrorRightHalf = false);
    bool imageButtonPair(const std::string& normalName, const std::string& activeName,
                         float x, float y, float w, float h, bool active, float alpha = 1, float tint = 1,
                         bool mirrorRightHalf = false);
    // ComUty_SideGuageDraw: the track at (x, y), the fill and knob for `value` 0..100
    // (active: the Vita's light cyan fill on the cursor's gauge; fill: where the fill ends, easing to the knob - < 0 at it)
    void gauge(float x, float y, int value, float alpha, bool active, float fill = -1);
    // ComUty_CmdBack type 2: the Back bar at (x, y), `pressed` lights it, `bob` 0..5 moves the arrows
    void backButton(float x, float y, int pressed, int bob, float alpha, const std::string& label = std::string()); // pressed: 0 none, 1 Back, 2 right, 3 left; optional font label
    // The value picker's arrows: vector triangles with the Back bar's original 0..5 bob.
    void pickerArrows(float leftX, float rightX, float y, float size, int bob, float alpha);
    // ComUty_CmdBack type 1 (the shop's): a 232-wide fading bar with a vector up-pointing triangle and a font-rendered label
    void backBar(float x, float y, bool pressed, float alpha, const std::string& label);
    // ComUty_CmdBack type 3: Back (x .. x + 114, faded in over 24, the word at + 36) and OK (x + 118 .. x + 208,
    // fading out to 232, its word (sheet (76, 224) 64 x 20) at (+126, +2)); `pressed` 1 lights Back, 5 OK
    void backOkBar(float x, float y, int pressed, float alpha, const std::string& label, const std::string& okLabel);
    // The 14 x 14 digits of sheet 0 (0 at (0, 0), then every 14 units) and "/" (picture 66)
    void digit(int d, float x, float y, float alpha = 1);

private:
    float sx_ = 0, sy_ = 0, k_ = 1, dx_ = 0, dy_ = 0, fx_ = 0, fy_ = 0, fk_ = 1;
    float menuFont_ = 14;
    bool outline_ = true;
    bool cleanOutline_ = true;
    void edge(const Texture& tex, float x, float y, float w, float h, float k, float alpha);
    void edgePadded(const Texture& tex, float x, float y, float w, float h, float tint, float alpha);
    bool loadIconAtlas(const std::string& name, float expectedAspect);
    void sheetPiece(float x, float y, float w, float h, float u, float v, float sourceW, float sourceH,
                    float alpha, float r, float g, float b);
    float X(float x) const { return fx_ + (sx_ + (x - sx_) * k_ + dx_) * fk_; }
    float Y(float y) const { return fy_ + (sy_ + (y - sy_) * k_ + dy_) * fk_; }
    float K() const { return k_ * fk_; }
    Renderer* r_ = nullptr;
    const Texture* sheet_ = nullptr;
    std::string hdDirectory_;
    struct IconAtlas {
        Texture texture;
        bool tried = false;
    };
    std::map<std::string, IconAtlas> iconAtlases_;
    std::string iconAtlasDir_;
    bool hdTexturesEnabled_ = false;
    const Font* font_ = nullptr;
    struct Cached {
        Texture tex;
        Texture edgeTex; // dilated glyph alpha, drawn once behind the face
        float w = 0, h = 0, density = 0; // glyph bounds in logical pixels
        float pad = 0; // transparent border around both cached textures
        int generation = -1;
    };
    std::map<std::string, Cached> text_;
    std::map<std::array<uint8_t, 8>, Texture> gradients_;
    Texture resultDiscTex_;
    int resultDiscCorePixels_ = 0;
    struct ImageButtonPair {
        std::array<Texture, 2> states{}; // 0 normal, 1 active (turquoise highlight)
        bool tried = false;
    };
    std::map<std::string, ImageButtonPair> imageButtons_;
    Texture scrollMarkerTex_;
    int scrollMarkerCoreW_ = 0;
    int scrollMarkerCoreH_ = 0;
    std::array<Texture, 2> promptButtonTex_{};
    std::array<int, 2> promptButtonTexCorePixels_{};
    std::array<bool, 2> promptButtonTexXbox_{};
    bool xboxPrompts_ = false;
    void arrowTriangle(float x, float y, float w, float h, bool pointsRight, float alpha);
    void promptButton(float x, float y, float size, bool secondary, float alpha);
    void crossButton(float x, float y, float size, float alpha);
    Cached& rasterise(const std::string& s, float size, bool perGlyphVerticalGradient = false,
                      bool darkVerticalGradient = false, float letterSpacing = 0,
                      bool scenarioVerticalGradient = false,
                      const float* gradientTop = nullptr, const float* gradientBottom = nullptr);
};

} // namespace cr
