#pragma once
// The validated Windows presentation is the application contract, independent of
// the native windowing/rendering backend. Do not introduce platform-specific layouts.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
namespace cyimg::presentation {
inline constexpr uint32_t background = 0x111214, panel = 0x1C1D21, accent = 0x4AA8FF, white = 0xFFFFFF,
                          grey = 0xA8ADB5;
inline constexpr float barHeight = 52, optionsHeight = 40, buttonSize = 36, buttonGap = 2, separator = 10,
                       layerPanelWidth = 236, toolLeft = 10;
struct Rect {
    float left, top, right, bottom;
};
inline Rect layers(float w, float h, float s = 1) {
    return {w - 246 * s, 100 * s, w - 10 * s, std::max(160 * s, h - 12 * s)};
}
inline Rect viewer(float w, float h, bool strip, float s = 1) {
    return {8 * s, 60 * s, std::max(9 * s, w - 8 * s), std::max(61 * s, h - (strip ? 94 : 12) * s)};
}
inline Rect retouch(float w, float h, bool side = true, float s = 1) {
    return {64 * s, 100 * s, std::max(65 * s, w - (side ? 256 : 12) * s), std::max(101 * s, h - 74 * s)};
}
inline Rect develop(float w, float h, float s = 1) {
    return {12 * s, 100 * s, std::max(13 * s, w - 324 * s), std::max(101 * s, h - 12 * s)};
}
inline Rect gallery(float w, float h, float s = 1) {
    float gw = std::min(780 * s, w - 20 * s), gh = std::min(680 * s, h - 20 * s);
    return {(w - gw) / 2, (h - gh) / 2, (w + gw) / 2, (h + gh) / 2};
}
struct Tool {
    int tool;
    const char *tip;
    const char *shortcut;
};
inline constexpr Tool tools[] = {
    {12, "edit.tool.move", "V"},   {11, "edit.tool.select", "S"},   {10, "edit.tool.crop", "C"},
    {9, "edit.tool.picker", "I"},  {1, "edit.tool.brush", "B"},     {2, "edit.tool.eraser", "G"},
    {8, "edit.tool.fill", "F"},    {13, "edit.tool.gradient", "D"}, {7, "edit.tool.text", "T"},
    {3, "edit.tool.line", "L"},    {4, "edit.tool.arrow", "A"},     {5, "edit.tool.rect", "R"},
    {6, "edit.tool.ellipse", "O"}, {0, "edit.tool.hand", "H"}};
inline constexpr uint32_t palette[] = {0x000000, 0x7F7F7F, 0xC3C3C3, 0xFFFFFF, 0x880015, 0xE53935,
                                       0xFF7F27, 0xFFC90E, 0x22B14C, 0x00A2E8, 0x3F48CC, 0xA349A4,
                                       0xB97A57, 0xFFAEC9, 0x99D9EA, 0x7092BE};
struct Template {
    const char *key;
    unsigned w, h;
};
inline constexpr Template templates[3][6] = {{{"newdoc.hd", 1920, 1080},
                                              {"newdoc.4k", 3840, 2160},
                                              {"newdoc.square", 1080, 1080},
                                              {"newdoc.portrait", 1080, 1350},
                                              {"newdoc.story", 1080, 1920},
                                              {"newdoc.banner", 2560, 1440}},
                                             {{"newdoc.landscape", 3000, 2000},
                                              {"newdoc.portrait", 2000, 3000},
                                              {"newdoc.standard", 2400, 1800},
                                              {"newdoc.square", 2400, 2400},
                                              {"newdoc.panorama", 3600, 1200},
                                              {"newdoc.wallpaper", 2560, 1600}},
                                             {{"newdoc.a4", 2480, 3508},
                                              {"newdoc.a4wide", 3508, 2480},
                                              {"newdoc.a5", 1748, 2480},
                                              {"newdoc.a3", 3508, 4961},
                                              {"newdoc.letter", 2550, 3300},
                                              {"newdoc.postcard", 1181, 1748}}};
enum ValFmt { kInt, kSigned, kPx, kDeg, kPct, kEv };
struct FxParam {
    const char *key;
    float min, max, def;
    int fmt;
    bool sq; // curseur quadratique (précision dans les petites valeurs)
};
struct FxDef {
    const char *key;
    int count;
    FxParam p[3];
};
inline constexpr FxDef effects[] = {
    {"edit.fx.brightness_contrast",
     2,
     {{"edit.fx.p.brightness", -100, 100, 0, kSigned, false},
      {"edit.fx.p.contrast", -100, 100, 0, kSigned, false}}},
    {"edit.fx.hue_saturation",
     3,
     {{"edit.fx.p.hue", -180, 180, 0, kDeg, false},
      {"edit.fx.p.saturation", -100, 100, 0, kSigned, false},
      {"edit.fx.p.lightness", -100, 100, 0, kSigned, false}}},
    {"edit.fx.exposure", 1, {{"edit.fx.p.exposure", -200, 200, 0, kEv, false}}},
    {"edit.fx.grayscale", 1, {{"edit.fx.p.intensity", 0, 100, 100, kPct, false}}},
    {"edit.fx.sepia", 1, {{"edit.fx.p.intensity", 0, 100, 100, kPct, false}}},
    {"edit.fx.invert", 1, {{"edit.fx.p.intensity", 0, 100, 100, kPct, false}}},
    {"edit.fx.blur", 1, {{"edit.fx.p.radius", 0, 250, 8, kPx, true}}},
    {"edit.fx.sharpen",
     2,
     {{"edit.fx.p.amount", 0, 300, 100, kPct, false}, {"edit.fx.p.radius", 0.5f, 50, 2, kPx, true}}},
    {"edit.fx.pixelate", 1, {{"edit.fx.p.block", 2, 200, 16, kPx, true}}},
    {"edit.fx.posterize", 1, {{"edit.fx.p.levels", 2, 16, 4, kInt, false}}},
    {"edit.fx.vignette",
     2,
     {{"edit.fx.p.strength", 0, 100, 60, kPct, false}, {"edit.fx.p.size", 0, 100, 50, kPct, false}}},
    {"edit.fx.emboss",
     2,
     {{"edit.fx.p.height", 1, 100, 10, kInt, false}, {"edit.fx.p.direction", 0, 360, 135, kDeg, false}}},
    {"edit.fx.temperature",
     2,
     {{"edit.fx.p.temperature", -100, 100, 0, kSigned, false},
      {"edit.fx.p.tint", -100, 100, 0, kSigned, false}}},
};
inline constexpr const char *effectIds[] = {"brightness_contrast",
                                            "hue_saturation",
                                            "exposure",
                                            "grayscale",
                                            "sepia",
                                            "invert",
                                            "blur",
                                            "sharpen",
                                            "pixelate",
                                            "posterize",
                                            "vignette",
                                            "emboss",
                                            "temperature"};
// BGRA test scene, used by both native renderers for actual effect previews.
inline std::vector<uint8_t> gallerySample() {
    constexpr uint32_t w = 240, h = 160;
    std::vector<uint8_t> pixels(w * h * 4);
    for (uint32_t y = 0; y < h; ++y)
        for (uint32_t x = 0; x < w; ++x) {
            float r = 55 + y * .7f, g = 125 + y * .5f, b = 210 + y * .15f;
            if ((int(x) - 183) * (int(x) - 183) + (int(y) - 31) * (int(y) - 31) < 18 * 18) {
                r = 255;
                g = 216;
                b = 90;
            }
            float ridge = 77 + 17 * std::sin(x * .027f) + 9 * std::cos(x * .065f);
            if (y > ridge) {
                r = 45 + y * .18f;
                g = 112 + y * .32f;
                b = 81 + y * .1f;
            }
            if (y > 105 + 12 * std::sin(x * .032f)) {
                r = 23 + y * .15f;
                g = 64 + y * .36f;
                b = 67 + y * .18f;
            }
            if (x > 43 && x < 96 && y > 66 && y < 112) {
                r = 241;
                g = 222;
                b = 182;
            }
            if (y > 43 && y < 72 && std::abs(int(x) - 69) < (int(y) - 43) * 1.2f) {
                r = 193;
                g = 65;
                b = 46;
            }
            if (x > 51 && x < 65 && y > 80 && y < 97) {
                r = 37;
                g = 71;
                b = 104;
            }
            if (x > 76 && x < 87 && y > 85 && y < 112) {
                r = 97;
                g = 57;
                b = 45;
            }
            float sphere = (x - 172.f) * (x - 172.f) + (y - 106.f) * (y - 106.f);
            if (sphere < 24 * 24) {
                float light = std::clamp(
                    1.f - std::sqrt((x - 162.f) * (x - 162.f) + (y - 96.f) * (y - 96.f)) / 55, .15f, 1.f);
                r = 250 * light;
                g = 75 * light;
                b = 135 * light;
            }
            if (y >= 138 && y < 149) {
                constexpr uint32_t colors[] = {0xE94E4E, 0xF3AC46, 0xF1D967, 0x64C783,
                                               0x50BCD1, 0x5979D6, 0xA078CB, 0xED83B2};
                auto c = colors[std::min(7u, x / 30)];
                r = float(c >> 16);
                g = float((c >> 8) & 255);
                b = float(c & 255);
            }
            if (y >= 149) {
                r = g = b = x * 255.f / (w - 1);
                if (x > 190)
                    r = g = b = ((x / 2 + y / 2) % 2) ? 230.f : 30.f;
            }
            auto p = &pixels[(y * w + x) * 4];
            p[0] = uint8_t(std::clamp(b, 0.f, 255.f));
            p[1] = uint8_t(std::clamp(g, 0.f, 255.f));
            p[2] = uint8_t(std::clamp(r, 0.f, 255.f));
            p[3] = 255;
        }
    return pixels;
}
} // namespace cyimg::presentation
// One order and tooltip identity for the viewer toolbar. The Windows glyphs stay
// unchanged; other backends draw the same symbols without redistributing OS fonts.
#define CYIMG_VIEWER_CONTROLS(B, S)                                                                          \
    B(Open, "\uE8E5", "viewer.btn.open")                                                                     \
    B(New, "\uE710", "document.new") B(SaveAs, "\uE74E", "viewer.btn.save_as")                               \
        B(OpenWith, "\uE7AC", "openwith.btn") B(Edit, "\uE70F", "viewer.btn.edit") S                         \
        B(ZoomOut, "\uE71F", "viewer.btn.zoom_out") B(ZoomIn, "\uE8A3", "viewer.btn.zoom_in")                \
            B(Fit, "\uE9A6", "viewer.btn.fit") B(Actual, "1:1", "viewer.btn.actual")                         \
                B(Rotate, "\uE7AD", "viewer.btn.rotate") B(Channel, "RVB", "viewer.btn.channels")            \
                    S B(Strip, "\uECA5", "viewer.btn.strip") B(Info, "\uE946", "viewer.btn.info")            \
                        B(Help, "\uE897", "viewer.btn.help") B(Slideshow, "\uE786", "viewer.btn.slideshow")  \
                            B(Settings, "\uE713", "viewer.btn.settings")                                     \
                                B(Full, "\uE740", "viewer.btn.fullscreen")
