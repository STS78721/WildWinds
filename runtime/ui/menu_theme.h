// Switch 2-inspired theme system for TotK Recompiled's in-game F1 menu (light, dark, and custom TOTK theme).
// Modeled after MKW-THWOMP's runtime/ui/menu/menu_theme.h & menu_look.cpp architecture while tailored for
// The Legend of Zelda: Tears of the Kingdom with bespoke Zonai/Hylian ImDrawList accents.
#pragma once
#include <math.h>
#include <string.h>

#include "imgui.h"

extern "C" {
#include "cfg.h"
}

namespace totk_theme {

enum MenuTheme {
    THEME_TOTK = 0,
    THEME_DARK = 1,
    THEME_LIGHT = 2,
    THEME_WILDWINDS = 3,
};

inline MenuTheme g_active = THEME_TOTK;

inline ImU32 kBackdrop, kPanel, kHeader, kSidebar, kDivider;
inline ImU32 kText, kTextSoft, kTextDim, kTextOff;
inline ImU32 kAccent, kAccentAlt, kAccentSoft, kAccentText;
inline ImU32 kRowSel, kRowHover, kRowBorder, kWarn, kHelp;
inline ImU32 kButtonHover, kButtonActive, kScroll;
inline ImU32 kGoldBand, kJadeBand;

inline MenuTheme current_from_cfg() {
    const char *v = cfg_value("TOTK_MENU_THEME");
    if (v && !strcmp(v, "wildwinds")) return THEME_WILDWINDS;
    if (!v || !*v || !strcmp(v, "totk")) return THEME_TOTK;
    if (!strcmp(v, "light")) return THEME_LIGHT;
    if (!strcmp(v, "dark")) return THEME_DARK;
    return THEME_TOTK;
}

inline void apply_palette(MenuTheme t) {
    g_active = t;
    if (t == THEME_LIGHT) {
        kBackdrop = IM_COL32(12, 16, 20, 150);
        kPanel = IM_COL32(240, 241, 244, 255);
        kHeader = IM_COL32(251, 251, 252, 255);
        kSidebar = IM_COL32(226, 228, 233, 255);
        kDivider = IM_COL32(202, 205, 212, 255);
        kText = IM_COL32(34, 36, 42, 255);
        kTextSoft = IM_COL32(84, 88, 98, 255);
        kTextDim = IM_COL32(128, 132, 142, 255);
        kTextOff = IM_COL32(168, 172, 180, 255);
        kAccent = IM_COL32(0, 174, 212, 255);
        kAccentAlt = IM_COL32(14, 154, 134, 255);
        kAccentSoft = IM_COL32(0, 174, 212, 65);
        kAccentText = IM_COL32(0, 122, 162, 255);
        kRowSel = IM_COL32(255, 255, 255, 255);
        kRowHover = IM_COL32(255, 255, 255, 175);
        kRowBorder = IM_COL32(206, 210, 218, 255);
        kWarn = IM_COL32(198, 86, 18, 255);
        kHelp = IM_COL32(251, 251, 252, 255);
        kButtonHover = IM_COL32(226, 246, 252, 255);
        kButtonActive = IM_COL32(194, 236, 247, 255);
        kScroll = IM_COL32(180, 184, 192, 255);
        kGoldBand = kAccentAlt;
        kJadeBand = kAccent;
    } else if (t == THEME_DARK) {
        kBackdrop = IM_COL32(0, 0, 0, 175);
        kPanel = IM_COL32(24, 25, 30, 255);
        kHeader = IM_COL32(32, 33, 39, 255);
        kSidebar = IM_COL32(17, 18, 22, 255);
        kDivider = IM_COL32(58, 60, 68, 255);
        kText = IM_COL32(238, 239, 243, 255);
        kTextSoft = IM_COL32(182, 185, 196, 255);
        kTextDim = IM_COL32(130, 134, 146, 255);
        kTextOff = IM_COL32(88, 90, 102, 255);
        kAccent = IM_COL32(232, 46, 56, 255);
        kAccentAlt = IM_COL32(236, 194, 84, 255);
        kAccentSoft = IM_COL32(232, 46, 56, 78);
        kAccentText = IM_COL32(255, 104, 110, 255);
        kRowSel = IM_COL32(44, 46, 54, 255);
        kRowHover = IM_COL32(39, 41, 48, 205);
        kRowBorder = IM_COL32(66, 68, 78, 255);
        kWarn = IM_COL32(255, 160, 68, 255);
        kHelp = IM_COL32(30, 31, 38, 255);
        kButtonHover = IM_COL32(68, 36, 42, 255);
        kButtonActive = IM_COL32(104, 34, 42, 255);
        kScroll = IM_COL32(82, 84, 96, 255);
        kGoldBand = kAccent;
        kJadeBand = kDivider;
    } else if (t == THEME_WILDWINDS) {
        // THEME_WILDWINDS: Breath of the Wild Switch 2 Edition — Sheikah Slate obsidian-teal, Shrine Cyan & Ancient Amber.
        kBackdrop = IM_COL32(4, 10, 14, 186);
        kPanel = IM_COL32(13, 24, 30, 255);
        kHeader = IM_COL32(18, 34, 42, 255);
        kSidebar = IM_COL32(10, 19, 25, 255);
        kDivider = IM_COL32(42, 82, 96, 255);
        kText = IM_COL32(238, 248, 250, 255);
        kTextSoft = IM_COL32(174, 210, 218, 255);
        kTextDim = IM_COL32(120, 158, 168, 255);
        kTextOff = IM_COL32(72, 104, 114, 255);
        kAccent = IM_COL32(44, 230, 255, 255);
        kAccentAlt = IM_COL32(240, 180, 76, 255);
        kAccentSoft = IM_COL32(44, 230, 255, 64);
        kAccentText = IM_COL32(118, 242, 255, 255);
        kRowSel = IM_COL32(22, 46, 56, 255);
        kRowHover = IM_COL32(18, 38, 47, 215);
        kRowBorder = IM_COL32(48, 102, 118, 255);
        kWarn = IM_COL32(252, 164, 72, 255);
        kHelp = IM_COL32(15, 29, 36, 255);
        kButtonHover = IM_COL32(26, 62, 74, 255);
        kButtonActive = IM_COL32(34, 86, 102, 255);
        kScroll = IM_COL32(58, 122, 138, 255);
        kGoldBand = IM_COL32(240, 180, 76, 220);
        kJadeBand = IM_COL32(54, 188, 146, 200);
    } else {
        // THEME_TOTK: SkywardTears Switch 2 Celestial — deep sapphire-indigo, luminous sky azure & sacred gold.
        kBackdrop = IM_COL32(4, 8, 18, 188);
        kPanel = IM_COL32(13, 22, 40, 255);
        kHeader = IM_COL32(18, 31, 56, 255);
        kSidebar = IM_COL32(9, 16, 30, 255);
        kDivider = IM_COL32(44, 72, 114, 255);
        kText = IM_COL32(243, 246, 252, 255);
        kTextSoft = IM_COL32(184, 204, 232, 255);
        kTextDim = IM_COL32(130, 154, 188, 255);
        kTextOff = IM_COL32(78, 98, 128, 255);
        kAccent = IM_COL32(56, 217, 255, 255);
        kAccentAlt = IM_COL32(244, 204, 96, 255);
        kAccentSoft = IM_COL32(56, 217, 255, 68);
        kAccentText = IM_COL32(244, 204, 96, 255);
        kRowSel = IM_COL32(22, 39, 68, 255);
        kRowHover = IM_COL32(19, 33, 58, 215);
        kRowBorder = IM_COL32(48, 80, 128, 255);
        kWarn = IM_COL32(252, 178, 86, 255);
        kHelp = IM_COL32(16, 28, 50, 255);
        kButtonHover = IM_COL32(28, 52, 88, 255);
        kButtonActive = IM_COL32(38, 72, 118, 255);
        kScroll = IM_COL32(62, 104, 158, 255);
        kGoldBand = IM_COL32(244, 204, 96, 225);
        kJadeBand = IM_COL32(26, 138, 202, 215);
    }
}

inline ImVec4 v4(ImU32 c) { return ImGui::ColorConvertU32ToFloat4(c); }

inline void fill_base_style(ImGuiStyle &s) {
    MenuTheme t = current_from_cfg();
    apply_palette(t);
    s = ImGuiStyle();
    s.WindowPadding = ImVec2(26, 20);
    s.FramePadding = ImVec2(16, 9);
    s.ItemSpacing = ImVec2(12, 8);
    s.ScrollbarSize = 10;
    s.WindowBorderSize = (t == THEME_TOTK) ? 1.5f : 1.0f;
    s.WindowRounding = (t == THEME_TOTK) ? 14.0f : 18.0f;
    s.ChildRounding = 10.0f;
    s.FrameRounding = (t == THEME_TOTK) ? 12.0f : 20.0f;
    s.PopupRounding = 12.0f;
    s.GrabRounding = 8.0f;
    s.ScrollbarRounding = 8.0f;

    ImVec4 *c = s.Colors;
    c[ImGuiCol_WindowBg] = v4(kPanel);
    c[ImGuiCol_PopupBg] = v4(kHeader);
    c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_Border] = (t == THEME_TOTK) ? v4(IM_COL32(214, 176, 78, 120)) : v4(kDivider);
    c[ImGuiCol_Text] = v4(kText);
    c[ImGuiCol_TextDisabled] = v4(kTextDim);
    c[ImGuiCol_FrameBg] = v4(kSidebar);
    c[ImGuiCol_FrameBgHovered] = v4(kRowHover);
    c[ImGuiCol_FrameBgActive] = v4(kRowSel);
    c[ImGuiCol_SliderGrab] = v4(kAccent);
    c[ImGuiCol_SliderGrabActive] = v4(kAccentText);
    c[ImGuiCol_CheckMark] = v4(kAccent);
    c[ImGuiCol_Button] = v4(kHeader);
    c[ImGuiCol_ButtonHovered] = v4(kButtonHover);
    c[ImGuiCol_ButtonActive] = v4(kButtonActive);
    c[ImGuiCol_Header] = v4(kAccentSoft);
    c[ImGuiCol_HeaderHovered] = v4(kRowHover);
    c[ImGuiCol_HeaderActive] = v4(kButtonActive);
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab] = v4(kScroll);
    c[ImGuiCol_ScrollbarGrabHovered] = v4(kTextDim);
    c[ImGuiCol_ScrollbarGrabActive] = v4(kTextSoft);
    c[ImGuiCol_NavCursor] = v4(kAccent);
    c[ImGuiCol_ModalWindowDimBg] = v4(kBackdrop);
    c[ImGuiCol_Separator] = v4(kDivider);
}

// Button circle hint ("A", "B") drawn procedurally so Roboto needs no special icon glyphs.
inline void hint_glyph(ImDrawList *dl, ImVec2 c, float rad, const char *letter) {
    dl->AddCircleFilled(c, rad, kText);
    ImFont *font = ImGui::GetFont();
    float fs = rad * 1.25f;
    ImVec2 ts = font->CalcTextSizeA(fs, FLT_MAX, 0, letter);
    dl->AddText(font, fs, ImVec2(c.x - ts.x * 0.5f, c.y - ts.y * 0.5f), kHeader, letter);
}

// Pill key/shoulder hint ("L", "R") drawn procedurally.
inline float hint_pill(ImDrawList *dl, ImVec2 p, float h, const char *letter) {
    ImFont *font = ImGui::GetFont();
    float fs = h * 0.62f;
    ImVec2 ts = font->CalcTextSizeA(fs, FLT_MAX, 0, letter);
    float w = ts.x + h * 0.9f;
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), kText, h * 0.5f);
    dl->AddText(font, fs, ImVec2(p.x + (w - ts.x) * 0.5f, p.y + (h - ts.y) * 0.5f), kHeader, letter);
    return w;
}

// Custom WildWinds (Breath of the Wild) Sheikah Slate Eye emblem: glowing Shrine Cyan iris, 3 crest lashes & teardrop.
inline void draw_wildwinds_crest(ImDrawList *dl, ImVec2 c, float r, double t_sec) {
    float pulse = 0.84f + 0.16f * sinf((float)(t_sec * 1.6));
    ImU32 cyan = IM_COL32(44, 230, 255, (int)(255.0f * pulse));
    ImU32 cyan_soft = IM_COL32(44, 230, 255, (int)(44.0f * pulse));
    ImU32 amber = kAccentAlt;
    ImU32 slate_bg = IM_COL32(9, 20, 26, 235);

    // Soft Shrine glow halo + carved slate bezel
    dl->AddCircleFilled(c, r * 1.18f, cyan_soft, 32);
    dl->AddCircleFilled(c, r * 1.04f, slate_bg, 32);
    dl->AddCircle(c, r * 1.02f, amber, 32, fmaxf(1.3f, r * 0.085f));
    dl->AddCircle(c, r * 0.86f, IM_COL32(44, 230, 255, 130), 28, fmaxf(1.0f, r * 0.055f));

    // Almond Sheikah Eye contour (upper and lower parabolic arcs)
    constexpr int N = 14;
    ImVec2 upper[N + 1], lower[N + 1];
    float ew = r * 0.64f, eh = r * 0.30f, ey = c.y - r * 0.03f;
    for (int i = 0; i <= N; i++) {
        float u = (float)i / (float)N;
        float x = c.x - ew + u * (2.0f * ew);
        float arch = sinf(u * 3.14159265f);
        upper[i] = ImVec2(x, ey - arch * eh);
        lower[i] = ImVec2(x, ey + arch * eh);
    }
    float lw = fmaxf(1.5f, r * 0.095f);
    dl->AddPolyline(upper, N + 1, cyan, 0, lw);
    dl->AddPolyline(lower, N + 1, cyan, 0, lw);

    // Glowing Sheikah Eye iris ring & pupil diamond
    dl->AddCircle(ImVec2(c.x, ey), r * 0.22f, cyan, 20, fmaxf(1.2f, r * 0.08f));
    float pr = r * 0.11f;
    dl->AddQuadFilled(ImVec2(c.x, ey - pr), ImVec2(c.x + pr, ey), ImVec2(c.x, ey + pr), ImVec2(c.x - pr, ey), amber);

    // Three iconic Sheikah upper lashes radiating above the eye
    const float lash_angles[3] = {-1.5707963f - 0.50f, -1.5707963f, -1.5707963f + 0.50f};
    for (int i = 0; i < 3; i++) {
        float a = lash_angles[i];
        float ca = cosf(a), sa = sinf(a);
        ImVec2 p0(c.x + ca * (r * 0.38f), ey + sa * (r * 0.38f));
        ImVec2 p1(c.x + ca * (r * 0.68f), ey + sa * (r * 0.68f));
        dl->AddLine(p0, p1, cyan, fmaxf(1.3f, r * 0.085f));
    }

    // Iconic Sheikah teardrop centered below the eye
    float ty0 = ey + eh + r * 0.07f;
    float ty1 = ey + eh + r * 0.34f;
    float tr = r * 0.105f;
    dl->AddTriangleFilled(ImVec2(c.x, ty0), ImVec2(c.x + tr, ty1 - tr * 0.35f),
                          ImVec2(c.x - tr, ty1 - tr * 0.35f), amber);
    dl->AddCircleFilled(ImVec2(c.x, ty1 - tr * 0.25f), tr * 0.92f, amber, 12);
}

// Custom WildWinds Sheikah Slate circuit-constellation band: glowing cyan conduit, concentric shrine beacons & amber ticks.
inline void draw_sheikah_band(ImDrawList *dl, float x0, float x1, float y, float band_h, float edge, bool accent_below) {
    float span = x1 - x0;
    if (span <= 8.0f) return;
    dl->AddRectFilled(ImVec2(x0, y), ImVec2(x1, y + band_h), IM_COL32(8, 17, 23, 245));
    float cy = y + band_h * 0.5f;
    // Continuous recessed Sheikah circuit line
    dl->AddLine(ImVec2(x0 + 8.0f, cy), ImVec2(x1 - 8.0f, cy), IM_COL32(44, 230, 255, 72), fmaxf(1.0f, band_h * 0.12f));
    float step = fmaxf(band_h * 2.8f, 22.0f);
    int count = (int)(span / step);
    float xs = x0 + (span - count * step) * 0.5f;
    float dr = band_h * 0.32f;
    for (int i = 0; i < count; i++) {
        float cx = xs + (i + 0.5f) * step;
        if ((i % 4) == 0) {
            // Shrine beacon: concentric cyan ring + glowing amber core
            dl->AddCircle(ImVec2(cx, cy), dr * 1.15f, kAccent, 16, fmaxf(1.1f, band_h * 0.12f));
            dl->AddCircleFilled(ImVec2(cx, cy), dr * 0.48f, kGoldBand, 12);
        } else if ((i % 2) == 0) {
            // Hyrule meadow-emerald wind diamond
            dl->AddQuadFilled(ImVec2(cx, cy - dr), ImVec2(cx + dr * 1.25f, cy),
                              ImVec2(cx, cy + dr), ImVec2(cx - dr * 1.25f, cy), kJadeBand);
        } else {
            // Paired ancient amber slate dashes flanking the conduit
            float dx = dr * 0.9f, dy = dr * 0.65f;
            dl->AddLine(ImVec2(cx - dx, cy - dy), ImVec2(cx + dx, cy - dy), IM_COL32(240, 180, 76, 150), 1.1f);
            dl->AddLine(ImVec2(cx - dx, cy + dy), ImVec2(cx + dx, cy + dy), IM_COL32(240, 180, 76, 150), 1.1f);
        }
    }
    float ly = accent_below ? (y + band_h) : (y - edge);
    dl->AddRectFilled(ImVec2(x0, ly), ImVec2(x1, ly + edge), kAccent);
}

// Double-stepped Sheikah Slate corner brackets (luminous Shrine Cyan outer + Ancient Amber inner tick).
inline void draw_wildwinds_corners(ImDrawList *dl, ImVec2 a, ImVec2 b, float len, float thick) {
    ImU32 cy = kAccent;
    ImU32 am = kAccentAlt;
    float in_off = thick * 2.0f;
    float in_len = len * 0.48f;
    // Top-left
    dl->AddRectFilled(ImVec2(a.x, a.y), ImVec2(a.x + len, a.y + thick), cy);
    dl->AddRectFilled(ImVec2(a.x, a.y), ImVec2(a.x + thick, a.y + len), cy);
    dl->AddRectFilled(ImVec2(a.x + in_off, a.y + in_off), ImVec2(a.x + in_off + in_len, a.y + in_off + thick * 0.7f), am);
    // Top-right
    dl->AddRectFilled(ImVec2(b.x - len, a.y), ImVec2(b.x, a.y + thick), cy);
    dl->AddRectFilled(ImVec2(b.x - thick, a.y), ImVec2(b.x, a.y + len), cy);
    dl->AddRectFilled(ImVec2(b.x - in_off - in_len, a.y + in_off), ImVec2(b.x - in_off, a.y + in_off + thick * 0.7f), am);
    // Bottom-left
    dl->AddRectFilled(ImVec2(a.x, b.y - thick), ImVec2(a.x + len, b.y), cy);
    dl->AddRectFilled(ImVec2(a.x, b.y - len), ImVec2(a.x + thick, b.y), cy);
    dl->AddRectFilled(ImVec2(a.x + in_off, b.y - in_off - thick * 0.7f), ImVec2(a.x + in_off + in_len, b.y - in_off), am);
    // Bottom-right
    dl->AddRectFilled(ImVec2(b.x - len, b.y - thick), ImVec2(b.x, b.y), cy);
    dl->AddRectFilled(ImVec2(b.x - thick, b.y - len), ImVec2(b.x, b.y), cy);
    dl->AddRectFilled(ImVec2(b.x - in_off - in_len, b.y - in_off - thick * 0.7f), ImVec2(b.x - in_off, b.y - in_off), am);
}

// Subtle sidebar lower watermark: Sheikah compass rose + sweeping Hyrule wind ribbons above the L/R pills.
inline void draw_wildwinds_sidebar_motif(ImDrawList *dl, float x0, float side_w, float tabs_bottom, float pills_top,
                                         float scale, double t_sec) {
    float free_h = pills_top - tabs_bottom;
    if (free_h < 74.0f * scale) return;
    float cx = x0 + side_w * 0.5f;
    float cy = tabs_bottom + free_h * 0.50f;
    float r = fminf(free_h * 0.36f, side_w * 0.24f);
    float spin = (float)fmod(t_sec * 0.14, 6.2831853);

    // Subtle concentric shrine constellation rings
    dl->AddCircleFilled(ImVec2(cx, cy), r * 1.35f, IM_COL32(44, 230, 255, 11), 28);
    dl->AddCircle(ImVec2(cx, cy), r, IM_COL32(44, 230, 255, 52), 32, 1.2f * scale);
    dl->AddCircle(ImVec2(cx, cy), r * 0.68f, IM_COL32(240, 180, 76, 46), 24, 1.0f * scale);

    // 4 subtle rotating compass ticks on outer ring
    for (int i = 0; i < 4; i++) {
        float a = spin + i * 1.5707963f;
        float ca = cosf(a), sa = sinf(a);
        dl->AddLine(ImVec2(cx + ca * (r * 0.82f), cy + sa * (r * 0.82f)),
                    ImVec2(cx + ca * (r * 1.18f), cy + sa * (r * 1.18f)),
                    (i & 1) ? IM_COL32(44, 230, 255, 85) : IM_COL32(240, 180, 76, 95), 1.4f * scale);
    }

    // Miniature glowing Sheikah Eye silhouette centered inside compass
    float ew = r * 0.44f, eh = r * 0.21f;
    ImVec2 u_pts[9], l_pts[9];
    for (int i = 0; i <= 8; i++) {
        float u = (float)i / 8.0f;
        float x = cx - ew + u * 2.0f * ew;
        float arch = sinf(u * 3.14159265f);
        u_pts[i] = ImVec2(x, cy - arch * eh);
        l_pts[i] = ImVec2(x, cy + arch * eh);
    }
    dl->AddPolyline(u_pts, 9, IM_COL32(44, 230, 255, 120), 0, 1.3f * scale);
    dl->AddPolyline(l_pts, 9, IM_COL32(44, 230, 255, 120), 0, 1.3f * scale);
    dl->AddCircleFilled(ImVec2(cx, cy), r * 0.10f, IM_COL32(240, 180, 76, 150), 12);

    // Flanking subtle Hyrule wind curves left & right of compass
    for (int sgn = -1; sgn <= 1; sgn += 2) {
        ImVec2 w0(cx + sgn * r * 1.32f, cy - r * 0.16f);
        ImVec2 w1(cx + sgn * (side_w * 0.38f), cy - r * 0.34f);
        ImVec2 w2(cx + sgn * r * 1.24f, cy + r * 0.22f);
        ImVec2 w3(cx + sgn * (side_w * 0.34f), cy + r * 0.08f);
        dl->AddLine(w0, w1, IM_COL32(54, 188, 146, 75), 1.3f * scale);
        dl->AddLine(w2, w3, IM_COL32(44, 230, 255, 60), 1.1f * scale);
    }
}

// Custom SkywardTears Switch 2 emblem: Celestial Astrolabe ring, twin gold wing accents & Sacred Triforce.
inline void draw_totk_crest(ImDrawList *dl, ImVec2 c, float r, double t_sec) {
    ImU32 gold = kAccentAlt;
    ImU32 azure = kAccent;
    ImU32 ring_bg = IM_COL32(8, 16, 34, 225);
    dl->AddCircleFilled(c, r * 1.12f, IM_COL32(56, 217, 255, 28), 32);
    dl->AddCircleFilled(c, r * 1.04f, ring_bg, 32);
    dl->AddCircle(c, r, azure, 32, fmaxf(1.5f, r * 0.11f));
    dl->AddCircle(c, r * 0.78f, IM_COL32(244, 204, 96, 175), 24, fmaxf(1.0f, r * 0.06f));

    // Slowly orbiting cardinal celestial compass beams along the astral ring
    float spin = (float)fmod(t_sec * 0.30, 6.2831853);
    for (int i = 0; i < 4; i++) {
        float a = spin + i * 1.5707963f;
        float ca = cosf(a), sa = sinf(a);
        ImVec2 p0(c.x + ca * (r * 0.84f), c.y + sa * (r * 0.84f));
        ImVec2 p1(c.x + ca * (r * 1.18f), c.y + sa * (r * 1.18f));
        dl->AddLine(p0, p1, (i & 1) ? azure : gold, fmaxf(1.5f, r * 0.10f));
    }

    // Sacred Triforce centered cleanly inside the astral medallion
    float tri_h = r * 0.88f;
    float half_w = tri_h * 0.57735f;
    ImVec2 top(c.x, c.y - tri_h * (2.0f / 3.0f));
    ImVec2 mid_l(c.x - half_w * 0.5f, top.y + tri_h * 0.5f);
    ImVec2 mid_r(c.x + half_w * 0.5f, top.y + tri_h * 0.5f);
    ImVec2 bot_l(c.x - half_w, top.y + tri_h);
    ImVec2 bot_m(c.x, top.y + tri_h);
    ImVec2 bot_r(c.x + half_w, top.y + tri_h);
    dl->AddTriangleFilled(top, mid_r, mid_l, gold);
    dl->AddTriangleFilled(mid_l, bot_m, bot_l, gold);
    dl->AddTriangleFilled(mid_r, bot_r, bot_m, gold);
}

// Custom SkywardTears celestial sky-frieze: starlight diamond constellation bordered by luminous astral azure.
inline void draw_zonai_band(ImDrawList *dl, float x0, float x1, float y, float band_h, float edge, bool accent_below) {
    float span = x1 - x0;
    if (span <= 8.0f) return;
    dl->AddRectFilled(ImVec2(x0, y), ImVec2(x1, y + band_h), IM_COL32(8, 15, 30, 240));
    float cy = y + band_h * 0.5f;
    float step = fmaxf(band_h * 2.2f, 16.0f);
    int count = (int)(span / step);
    float xs = x0 + (span - count * step) * 0.5f;
    float dr = band_h * 0.34f;
    for (int i = 0; i < count; i++) {
        float cx = xs + (i + 0.5f) * step;
        ImVec2 p0(cx, cy - dr), p1(cx + dr * 1.15f, cy), p2(cx, cy + dr), p3(cx - dr * 1.15f, cy);
        bool major = (i % 4) == 0;
        dl->AddQuadFilled(p0, p1, p2, p3, major ? kAccent : kJadeBand);
        if (major) {
            float ir = dr * 0.45f;
            dl->AddQuadFilled(ImVec2(cx, cy - ir), ImVec2(cx + ir, cy), ImVec2(cx, cy + ir), ImVec2(cx - ir, cy),
                              kGoldBand);
        } else {
            dl->AddLine(ImVec2(cx - step * 0.36f, cy), ImVec2(cx - dr * 1.25f, cy), kGoldBand, 1.0f);
            dl->AddLine(ImVec2(cx + dr * 1.25f, cy), ImVec2(cx + step * 0.36f, cy), kGoldBand, 1.0f);
        }
    }
    float ly = accent_below ? (y + band_h) : (y - edge);
    dl->AddRectFilled(ImVec2(x0, ly), ImVec2(x1, ly + edge), kAccent);
}

// Carved gold Zonai corner filigree brackets for the TOTK custom theme.
inline void draw_totk_corners(ImDrawList *dl, ImVec2 a, ImVec2 b, float len, float thick) {
    ImU32 col = kAccentAlt;
    // Top-left
    dl->AddRectFilled(ImVec2(a.x, a.y), ImVec2(a.x + len, a.y + thick), col);
    dl->AddRectFilled(ImVec2(a.x, a.y), ImVec2(a.x + thick, a.y + len), col);
    // Top-right
    dl->AddRectFilled(ImVec2(b.x - len, a.y), ImVec2(b.x, a.y + thick), col);
    dl->AddRectFilled(ImVec2(b.x - thick, a.y), ImVec2(b.x, a.y + len), col);
    // Bottom-left
    dl->AddRectFilled(ImVec2(a.x, b.y - thick), ImVec2(a.x + len, b.y), col);
    dl->AddRectFilled(ImVec2(a.x, b.y - len), ImVec2(a.x + thick, b.y), col);
    // Bottom-right
    dl->AddRectFilled(ImVec2(b.x - len, b.y - thick), ImVec2(b.x, b.y), col);
    dl->AddRectFilled(ImVec2(b.x - thick, b.y - len), ImVec2(b.x, b.y), col);
}

}   // namespace totk_theme
