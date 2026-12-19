// rvn_ui.cpp - see rvn_ui.h
#include "rvn_ui.h"
#include <cmath>
#include "rvn_body_data.h"
#include <cstdio>
#include <cstring>
#include <cstdarg>
#include <cfloat>

namespace rvn {

// ---------- internals ----------
static Theme   g_theme;
static ImFont* g_bold = nullptr;
static float   g_fontSize = 15.0f;
static int     g_cols = 0;      // >0 while inside Columns()
static float   g_colWidth = 0.0f;
static int     g_bodyRect = -1;   // ImFontAtlasRectId of the silhouette

static ImVec4 Hex(unsigned rgb, float a = 1.0f) {
    return ImVec4(((rgb >> 16) & 0xFF) / 255.0f, ((rgb >> 8) & 0xFF) / 255.0f, (rgb & 0xFF) / 255.0f, a);
}
static ImVec4 Mix(const ImVec4& a, const ImVec4& b, float t) {
    return ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t);
}
static ImVec4 Alpha(ImVec4 c, float a) { c.w = a; return c; }
static ImU32 U32(const ImVec4& c) { return ImGui::GetColorU32(c); }
static const char* LabelEnd(const char* label) { const char* e = strstr(label, "##"); return e ? e : label + strlen(label); }

// Push a font change: bold and/or a different size. Works on ImGui 1.92+ (sized fonts) and older.
static void PushText(bool bold, float size) {
#if IMGUI_VERSION_NUM >= 19200
    ImGui::PushFont(bold ? g_bold : nullptr, size);
#else
    if (bold && g_bold) ImGui::PushFont(g_bold); else ImGui::PushFont(ImGui::GetFont());
    ImGui::SetWindowFontScale(size / g_fontSize);
#endif
}
static void PopText() {
#if IMGUI_VERSION_NUM < 19200
    ImGui::SetWindowFontScale(1.0f);
#endif
    ImGui::PopFont();
}

// Animated 0..1 value stored per widget id.
static float Anim(ImGuiID id, bool on, float speed = 14.0f) {
    float* t = ImGui::GetStateStorage()->GetFloatRef(id, on ? 1.0f : 0.0f);
    float target = on ? 1.0f : 0.0f, step = ImGui::GetIO().DeltaTime * speed;
    *t += (target - *t) * (step > 1.0f ? 1.0f : step);
    return *t;
}

// The ghost mark, drawn so no image file is needed.
static void DrawMark(ImDrawList* dl, ImVec2 p, float s, ImU32 body, ImU32 cut) {
    ImVec2 a(p.x + s * 0.12f, p.y + s * 0.04f), b(p.x + s * 0.88f, p.y + s * 0.92f);
    dl->AddRectFilled(a, b, body, s * 0.38f, ImDrawFlags_RoundCornersTop);
    float w = (b.x - a.x) / 3.0f;
    for (int i = 0; i < 3; i++) {
        float x = a.x + w * i;
        dl->AddTriangleFilled(ImVec2(x + w * 0.5f, b.y - s * 0.12f), ImVec2(x + w, b.y + 1), ImVec2(x, b.y + 1), cut);
    }
    dl->AddQuadFilled(ImVec2(p.x + s * 0.28f, p.y + s * 0.38f), ImVec2(p.x + s * 0.45f, p.y + s * 0.44f),
                      ImVec2(p.x + s * 0.44f, p.y + s * 0.50f), ImVec2(p.x + s * 0.30f, p.y + s * 0.46f), cut);
    dl->AddQuadFilled(ImVec2(p.x + s * 0.72f, p.y + s * 0.38f), ImVec2(p.x + s * 0.70f, p.y + s * 0.46f),
                      ImVec2(p.x + s * 0.56f, p.y + s * 0.50f), ImVec2(p.x + s * 0.55f, p.y + s * 0.44f), cut);
}

static void PushPill(const ImVec4& bg, const ImVec4& bgHover, const ImVec4& text, ImVec2 size) {
    const Theme& t = g_theme;
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, t.radiusControl);
    // A caller that passes its own height (hotkey row buttons are 24 px) gets the vertical
    // padding for THAT height: the control-height padding left no room under the text.
    float padY = (t.controlHeight - ImGui::GetFontSize()) * 0.5f;
    if (size.y > 0.0f) padY = (size.y - ImGui::GetFontSize()) * 0.5f;
    if (padY < 0.0f) padY = 0.0f;
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(18.0f, padY));
    ImGui::PushStyleColor(ImGuiCol_Button, bg);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, bgHover);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, Mix(bgHover, t.ground, 0.15f));
    ImGui::PushStyleColor(ImGuiCol_Text, text);
}
static void PopPill() { ImGui::PopStyleColor(4); ImGui::PopStyleVar(2); }

// ---------- theme ----------
// Colours from revenantcheats.store's own CSS variables (--bg, --surface, --ink, --accent, --ok, --warn, --bad).
Theme Revenant() {
    Theme t;
    t.ground = Hex(0xeef0f3);  t.surface = Hex(0xffffff); t.raised = Hex(0xe5ecf6); t.border = Hex(0xdcdee2);
    t.text = Hex(0x1c1c1c);    t.muted = Hex(0x6b6b6b);   t.faint = Hex(0x8a8a8a);
    t.accent = Hex(0x95a4fc);  t.positive = Hex(0x3e9b79); t.warning = Hex(0x9a7a1f); t.danger = Hex(0xd93d42);
    t.primaryBg = Hex(0x1c1c1c); t.primaryText = Hex(0xffffff);
    t.radiusWindow = 24.0f; t.radiusCard = 20.0f;
    return t;
}
Theme RevenantDark() {
    Theme t;
    t.ground = Hex(0x111215);  t.surface = Hex(0x24262c); t.raised = Hex(0x2f3239); t.border = Hex(0x26272b);
    t.text = Hex(0xecedf0);    t.muted = Hex(0xa3a4a8);   t.faint = Hex(0x8b8c90);
    t.accent = Hex(0x95a4fc);  t.positive = Hex(0x5cc29c); t.warning = Hex(0xe0b84a); t.danger = Hex(0xf0676b);
    t.primaryBg = Hex(0xecedf0); t.primaryText = Hex(0x111215);
    t.radiusWindow = 24.0f; t.radiusCard = 20.0f;
    return t;
}
Theme TasteDark() {
    Theme t;
    t.ground = Hex(0x000000);  t.surface = Hex(0x111111); t.raised = Hex(0x222222); t.border = Hex(0x1f1f1f);
    t.text = Hex(0xffffff);    t.muted = Hex(0xb4b4b4);   t.faint = Hex(0x949494);
    t.accent = Hex(0x7ae6c9);  t.positive = Hex(0x7ae6c9); t.warning = Hex(0xe5a93b); t.danger = Hex(0xe5566f);
    t.primaryBg = Hex(0xffffff); t.primaryText = Hex(0x000000);
    return t;
}
Theme ProMax() {
    Theme t;
    t.ground = Hex(0x0f0f23);  t.surface = Hex(0x1e1c35); t.raised = Hex(0x2a2847); t.border = Hex(0x4c1d95, 0.7f);
    t.text = Hex(0xe2e8f0);    t.muted = Hex(0xb6bfd0);   t.faint = Hex(0x94a3b8);
    t.accent = Hex(0xa78bfa);  t.positive = Hex(0x4ade80); t.warning = Hex(0xe5a93b); t.danger = Hex(0xf43f5e);
    t.primaryBg = Hex(0xf43f5e); t.primaryText = Hex(0xffffff);
    t.radiusWindow = 16.0f; t.radiusCard = 12.0f;
    return t;
}

const Theme& T() { return g_theme; }

void SetTheme(const Theme& t) {
    g_theme = t;
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowPadding = ImVec2(t.pad, t.pad);
    s.WindowRounding = t.radiusWindow;
    s.ChildRounding = t.radiusCard;
    s.PopupRounding = 12.0f;
    s.FrameRounding = 8.0f;
    s.GrabRounding = 999.0f;
    s.ScrollbarRounding = 999.0f;
    s.TabRounding = 8.0f;
    s.WindowBorderSize = 1.0f;
    s.ChildBorderSize = 0.0f;
    s.PopupBorderSize = 1.0f;
    s.FrameBorderSize = 0.0f;
    s.ItemSpacing = ImVec2(10.0f, 10.0f);
    s.ItemInnerSpacing = ImVec2(8.0f, 6.0f);
    s.ScrollbarSize = 9.0f;
    s.ScrollbarPadding = 2.0f;
    s.GrabMinSize = 14.0f;
    s.WindowMinSize = ImVec2(120.0f, 60.0f);

    ImVec4* c = s.Colors;
    c[ImGuiCol_Text] = t.text;
    c[ImGuiCol_TextDisabled] = t.faint;
    c[ImGuiCol_WindowBg] = t.ground;
    c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_PopupBg] = t.surface;
    c[ImGuiCol_Border] = t.border;
    c[ImGuiCol_BorderShadow] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_FrameBg] = t.raised;
    c[ImGuiCol_FrameBgHovered] = Mix(t.raised, t.text, 0.06f);
    c[ImGuiCol_FrameBgActive] = Mix(t.raised, t.text, 0.10f);
    c[ImGuiCol_TitleBg] = t.ground;
    c[ImGuiCol_TitleBgActive] = t.ground;
    c[ImGuiCol_TitleBgCollapsed] = t.ground;
    c[ImGuiCol_MenuBarBg] = t.surface;
    // The grab has to read against the card and the window, and the accent on press says the
    // scrollbar is a control, not a hairline. Padding keeps a transparent gap round the pill.
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab] = Mix(t.raised, t.text, 0.22f);
    c[ImGuiCol_ScrollbarGrabHovered] = Mix(t.raised, t.text, 0.38f);
    c[ImGuiCol_ScrollbarGrabActive] = t.accent;
    c[ImGuiCol_CheckMark] = t.accent;
    c[ImGuiCol_SliderGrab] = t.accent;
    c[ImGuiCol_SliderGrabActive] = Mix(t.accent, t.text, 0.3f);
    c[ImGuiCol_Button] = t.raised;
    c[ImGuiCol_ButtonHovered] = Mix(t.raised, t.text, 0.08f);
    c[ImGuiCol_ButtonActive] = Mix(t.raised, t.text, 0.14f);
    c[ImGuiCol_Header] = Mix(t.raised, t.text, 0.04f);
    c[ImGuiCol_HeaderHovered] = Mix(t.raised, t.text, 0.08f);
    c[ImGuiCol_HeaderActive] = Mix(t.raised, t.text, 0.12f);
    c[ImGuiCol_Separator] = t.border;
    c[ImGuiCol_SeparatorHovered] = t.accent;
    c[ImGuiCol_SeparatorActive] = t.accent;
    c[ImGuiCol_ResizeGrip] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ResizeGripHovered] = Alpha(t.accent, 0.4f);
    c[ImGuiCol_ResizeGripActive] = t.accent;
    c[ImGuiCol_Tab] = t.surface;
    c[ImGuiCol_TabHovered] = t.raised;
    c[ImGuiCol_TextSelectedBg] = Alpha(t.accent, 0.30f);
    c[ImGuiCol_ModalWindowDimBg] = ImVec4(0, 0, 0, 0.6f);
}

// Unpack the run-length encoded silhouette straight into a rectangle of the font atlas.
static void RegisterBody() {
#if IMGUI_VERSION_NUM >= 19200
    ImFontAtlas* atlas = ImGui::GetIO().Fonts;
    ImFontAtlasRect r;
    g_bodyRect = atlas->AddCustomRect(rvn_body_w, rvn_body_h, &r);
    if (g_bodyRect < 0) return;
    ImTextureData* tex = atlas->TexData;
    int i = 0;
    const int n = rvn_body_w * rvn_body_h;
    for (size_t k = 0; k + 1 < sizeof(rvn_body_rle) && i < n; k += 2) {
        unsigned char a = rvn_body_rle[k + 1];
        for (int run = 0; run < rvn_body_rle[k] && i < n; run++, i++) {
            unsigned char* p = (unsigned char*)tex->GetPixelsAt(r.x + i % rvn_body_w, r.y + i / rvn_body_w);
            if (tex->Format == ImTextureFormat_Alpha8) p[0] = a;
            else { p[0] = p[1] = p[2] = 255; p[3] = a; }
        }
    }
#endif
}

void Setup(const Theme& theme, const char* fontRegular, const char* fontBold, float fontSize) {
    ImGuiIO& io = ImGui::GetIO();
    g_fontSize = fontSize;
    if (fontRegular) {
        ImFont* f = io.Fonts->AddFontFromFileTTF(fontRegular, fontSize);
        if (f) io.FontDefault = f;
    }
    if (fontBold) g_bold = io.Fonts->AddFontFromFileTTF(fontBold, fontSize);
#if IMGUI_VERSION_NUM >= 19200
    ImGui::GetStyle().FontSizeBase = fontSize;
#endif
    RegisterBody();
    SetTheme(theme);
}

// ---------- layout ----------
void DrawLock(ImDrawList* dl, ImVec2 c, float s, ImU32 col) {
    // shackle (half ring) over a rounded body with a keyhole, centred on c by its full height
    const float pi = 3.14159265f;
    float r = s * 0.24f, stroke = s * 0.11f, gap = s * 0.04f, bw = s * 0.72f, bh = s * 0.52f;
    float height = r + stroke * 0.5f + gap + bh;
    float top = c.y - height * 0.5f + r + stroke * 0.5f;     // centre line of the shackle arc
    dl->PathArcTo(ImVec2(c.x, top), r, pi, pi * 2.0f, 12);
    dl->PathStroke(col, 0, stroke);
    dl->AddLine(ImVec2(c.x - r, top), ImVec2(c.x - r, top + gap + 1.0f), col, stroke);
    dl->AddLine(ImVec2(c.x + r, top), ImVec2(c.x + r, top + gap + 1.0f), col, stroke);
    ImVec2 b0(c.x - bw * 0.5f, top + gap), b1(c.x + bw * 0.5f, top + gap + bh);
    dl->AddRectFilled(b0, b1, col, s * 0.10f);
    ImU32 hole = ImGui::GetColorU32(ImGuiCol_WindowBg);
    float ky = (b0.y + b1.y) * 0.5f;
    dl->AddCircleFilled(ImVec2(c.x, ky - s * 0.03f), s * 0.07f, hole, 12);
    dl->AddRectFilled(ImVec2(c.x - s * 0.03f, ky - s * 0.02f), ImVec2(c.x + s * 0.03f, ky + s * 0.12f), hole);
}

static bool NavItem(const char* label, bool active, bool locked = false) {
    const Theme& t = g_theme;
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x, h = 34.0f;
    bool clicked = ImGui::InvisibleButton(label, ImVec2(w, h));
    bool hovered = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float hv = Anim(ImGui::GetItemID(), hovered || active);
    if (hv > 0.01f) dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), U32(Alpha(t.raised, (active ? 0.9f : 0.6f) * hv)), 8.0f);
    if (active) dl->AddCircleFilled(ImVec2(p.x + 12.0f, p.y + h * 0.5f), 3.0f, U32(t.accent));
    if (locked) DrawLock(dl, ImVec2(p.x + w - 16.0f, p.y + h * 0.5f), 12.0f, U32(t.faint));
    float fh = ImGui::GetFontSize();
    dl->AddText(ImVec2(p.x + 24.0f, p.y + (h - fh) * 0.5f), U32(active ? t.text : Mix(t.muted, t.text, hv * 0.5f)), label, LabelEnd(label));
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + h + 2.0f));
    ImGui::Dummy(ImVec2(0, 0));
    return clicked;
}


// ---------- smooth scrolling ----------

// One function owns the content pane's scrolling: the wheel moves a target, the view eases toward
// it, and the scrollbar is drawn here too (ImGui's is disabled with NoScrollbar) so it can be a
// rounded pill along the straight part of the edge instead of a rectangle through the corners.
static void SmoothScrollContent()
{
    static ImGuiID owner = 0;
    static float target = 0.0f, lastShown = 0.0f;
    static bool  dragging = false;

    const float cur  = ImGui::GetScrollY();
    const float maxY = ImGui::GetScrollMaxY();
    const ImGuiID id = ImGui::GetID("##rvn_content");
    if (owner != id) { owner = id; target = lastShown = cur; dragging = false; return; }

    // ImGui rounds Scroll to whole pixels after applying ScrollTarget. Compare with a tolerance:
    // a 0.3px difference is rounding, not a drag, and must not reset the target.
    if (cur > lastShown + 1.5f || cur < lastShown - 1.5f) target = cur;

    ImGuiIO& io = ImGui::GetIO();
    if (ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows) && io.MouseWheel != 0.0f)
        target -= io.MouseWheel * ImGui::GetTextLineHeightWithSpacing() * 5.0f;

    if (maxY > 0.0f) {
        const ImVec2 wp = ImGui::GetWindowPos();
        const float wh = ImGui::GetWindowHeight();
        const float ww = ImGui::GetWindowWidth();
        const float pad = 3.0f, barW = 6.0f;
        // Only the straight part of the edge: stop t.radiusWindow short of the corners.
        const float corner = g_theme.radiusWindow;
        const float x0 = wp.x + ww - pad - barW;
        const float y0 = wp.y + corner, y1 = wp.y + wh - corner;
        float thumbH = (y1 - y0) * ((y1 - y0) / ((y1 - y0) + maxY));
        if (thumbH < 24.0f) thumbH = 24.0f;
        if (thumbH > y1 - y0) thumbH = y1 - y0;

        // Plain mouse maths, NOT an InvisibleButton: an item placed in screen coords at the window
        // top has a content-space Y equal to the scroll offset while scrolled, so it would grow the
        // content size every frame and the scroll range with it.
        const ImVec2 mp = io.MousePos;
        const bool over = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows) &&
                          mp.x >= x0 - 4.0f && mp.x <= x0 + barW + 4.0f &&
                          mp.y >= y0 && mp.y <= y1;
        if (!dragging && over && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) dragging = true;
        if (dragging && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) dragging = false;
        if (dragging) {
            float rel = (mp.y - y0 - thumbH * 0.5f) / (y1 - y0 - thumbH);
            rel = rel < 0.0f ? 0.0f : (rel > 1.0f ? 1.0f : rel);
            target = rel * maxY;
        }
        const bool hot = over || dragging;

        ImDrawList* dl = ImGui::GetWindowDrawList();
        const float t  = cur / maxY;
        const float ty = y0 + (y1 - y0 - thumbH) * t;
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + barW, y1), U32(Alpha(g_theme.raised, 0.6f)), barW * 0.5f);
        dl->AddRectFilled(ImVec2(x0, ty), ImVec2(x0 + barW, ty + thumbH),
                          U32(Alpha(g_theme.text, hot ? 0.50f : 0.28f)), barW * 0.5f);
    }

    if (target < 0.0f) target = 0.0f;
    if (target > maxY) target = maxY;

    const float dt = io.DeltaTime;
    float k = 1.0f - expf(-dt * 16.0f);
    float next = cur + (target - cur) * k;
    if (fabsf(target - next) < 0.05f) next = target;
    ImGui::SetScrollY(next);
    lastShown = next;
}

bool BeginApp(const char* brand, const char* const* pages, int pageCount, int* currentPage, ImVec2 size, bool* open, const bool* lockedPages) {
    const Theme& t = g_theme;
    ImGui::SetNextWindowSize(size, ImGuiCond_FirstUseEver);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    bool visible = ImGui::Begin(brand, open, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse |
                                              ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();

    // sidebar
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 18.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
    ImGui::BeginChild("##rvn_side", ImVec2(t.sidebarWidth, 0), ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoScrollbar);
    {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 p = ImGui::GetCursorScreenPos();
        DrawMark(dl, ImVec2(p.x + 8.0f, p.y), 24.0f, U32(t.text), U32(t.ground));
        ImGui::SetCursorScreenPos(ImVec2(p.x + 42.0f, p.y + 2.0f));
        PushText(true, 17.0f);
        ImGui::TextUnformatted(brand, LabelEnd(brand));
        PopText();
        ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + 58.0f));
        ImGui::PushStyleColor(ImGuiCol_Text, t.faint);
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 12.0f);
        PushText(false, g_fontSize - 2.0f);
        ImGui::TextUnformatted("Menu");
        PopText();
        ImGui::PopStyleColor();
        ImGui::Dummy(ImVec2(0, 8.0f));
        const int pageBeforeNav = currentPage ? *currentPage : -1;
        for (int i = 0; i < pageCount; i++)
            if (NavItem(pages[i], currentPage && *currentPage == i, lockedPages && lockedPages[i]) && currentPage) *currentPage = i;
        if (currentPage && *currentPage != pageBeforeNav) NotifyContentChanged();
        if (open) {
            float bottom = ImGui::GetWindowHeight() - 18.0f - 34.0f;
            if (ImGui::GetCursorPosY() < bottom) ImGui::SetCursorPosY(bottom);
            if (NavItem("Close##rvn_close", false)) *open = false;
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar(2);

    // divider
    ImVec2 wp = ImGui::GetWindowPos();
    ImGui::GetWindowDrawList()->AddLine(ImVec2(wp.x + t.sidebarWidth, wp.y), ImVec2(wp.x + t.sidebarWidth, wp.y + ImGui::GetWindowHeight()), U32(t.border));

    // content
    ImGui::SameLine(0.0f, 0.0f);
    // A 10px gutter on the right for the kit's own scrollbar (ImGui's would be clipped square).
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(t.pad + 16.0f, t.pad));
    ImGui::BeginChild("##rvn_content", ImVec2(0, 0),
                      ImGuiChildFlags_AlwaysUseWindowPadding,   // child flags
                      ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoScrollbar);
    ImGui::PopStyleVar();
    SmoothScrollContent();
    return visible;
}

void EndApp() {
    ImGui::EndChild();
    ImGui::End();
}

bool BeginWindow(const char* title, ImVec2 size, bool* open, bool noScroll) {
    const Theme& t = g_theme;
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse;
    if (noScroll) flags |= ImGuiWindowFlags_NoScrollbar;
    if (size.y <= 0.0f) { flags |= ImGuiWindowFlags_AlwaysAutoResize; ImGui::SetNextWindowSizeConstraints(ImVec2(size.x, 0), ImVec2(size.x, FLT_MAX)); }
    else ImGui::SetNextWindowSize(size, ImGuiCond_FirstUseEver);
    bool visible = ImGui::Begin(title, open, flags);
    ImVec2 p = ImGui::GetCursorScreenPos();
    PushText(true, 17.0f);
    ImGui::TextUnformatted(title, LabelEnd(title));
    PopText();
    if (open) {
        float s = 26.0f;
        ImVec2 bp(ImGui::GetWindowPos().x + ImGui::GetWindowWidth() - t.pad - s, p.y - 3.0f);
        ImGui::SetCursorScreenPos(bp);
        if (ImGui::InvisibleButton("##rvn_x", ImVec2(s, s))) *open = false;
        ImDrawList* dl = ImGui::GetWindowDrawList();
        bool hv = ImGui::IsItemHovered();
        dl->AddCircleFilled(ImVec2(bp.x + s * 0.5f, bp.y + s * 0.5f), s * 0.5f, U32(hv ? Mix(t.raised, t.text, 0.1f) : t.raised));
        ImU32 xc = U32(hv ? t.text : t.muted);
        float c = s * 0.5f, r = 4.5f;
        dl->AddLine(ImVec2(bp.x + c - r, bp.y + c - r), ImVec2(bp.x + c + r, bp.y + c + r), xc, 1.5f);
        dl->AddLine(ImVec2(bp.x + c + r, bp.y + c - r), ImVec2(bp.x + c - r, bp.y + c + r), xc, 1.5f);
        ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + 28.0f));
    }
    ImGui::Dummy(ImVec2(0, 4.0f));
    return visible;
}

void EndWindow() { ImGui::End(); }

void BeginCard(const char* id, const char* title, float width) {
    const Theme& t = g_theme;
    if (width <= 0.0f && g_cols > 0) width = g_colWidth;
    ImGui::PushStyleColor(ImGuiCol_ChildBg, t.surface);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, t.radiusCard);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(t.pad, t.pad - 2.0f));
    ImGui::BeginChild(id, ImVec2(width, 0), ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoScrollbar);
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();
    if (title) { Heading(title); ImGui::Dummy(ImVec2(0, 2.0f)); }
}

void EndCard() { ImGui::EndChild(); }

void Columns(int count) {
    g_cols = count < 1 ? 1 : count;
    float avail = ImGui::GetContentRegionAvail().x;
    g_colWidth = (avail - g_theme.gap * (g_cols - 1)) / g_cols;
}
void NextColumn() { ImGui::SameLine(0.0f, g_theme.gap); }
void EndColumns() { g_cols = 0; g_colWidth = 0.0f; ImGui::Dummy(ImVec2(0, g_theme.gap - ImGui::GetStyle().ItemSpacing.y)); }

void PageTitle(const char* title, const char* subtitle) {
    PushText(true, 22.0f);
    ImGui::TextUnformatted(title);
    PopText();
    if (subtitle) {
        ImGui::PushStyleColor(ImGuiCol_Text, g_theme.muted);
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(subtitle);
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
    }
    ImGui::Dummy(ImVec2(0, g_theme.gap * 0.5f));
}

void Heading(const char* text) {
    PushText(true, g_fontSize + 1.0f);
    ImGui::TextUnformatted(text, LabelEnd(text));
    PopText();
}

void TextMuted(const char* fmt, ...) {
    ImGui::PushStyleColor(ImGuiCol_Text, g_theme.muted);
    va_list args; va_start(args, fmt);
    ImGui::TextWrappedV(fmt, args);
    va_end(args);
    ImGui::PopStyleColor();
}

void Spacer(float h) { ImGui::Dummy(ImVec2(0, h < 0 ? g_theme.gap : h)); }

void Separator() {
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    ImGui::GetWindowDrawList()->AddLine(ImVec2(p.x, p.y + 4.0f), ImVec2(p.x + w, p.y + 4.0f), U32(Mix(g_theme.raised, g_theme.surface, 0.3f)));
    ImGui::Dummy(ImVec2(w, 8.0f));
}

// ---------- widgets ----------
bool Button(const char* label, ImVec2 size) {
    const Theme& t = g_theme;
    PushPill(t.primaryBg, Mix(t.primaryBg, t.ground, 0.12f), t.primaryText, size);
    bool r = ImGui::Button(label, size);
    PopPill();
    return r;
}

bool GhostButton(const char* label, ImVec2 size) {
    const Theme& t = g_theme;
    PushPill(ImVec4(0, 0, 0, 0), Alpha(t.raised, 0.7f), t.text, size);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
    ImGui::PushStyleColor(ImGuiCol_Border, Mix(t.raised, t.text, 0.18f));
    bool r = ImGui::Button(label, size);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    PopPill();
    return r;
}

bool DangerButton(const char* label, ImVec2 size) {
    const Theme& t = g_theme;
    PushPill(ImVec4(0, 0, 0, 0), Alpha(t.danger, 0.12f), t.danger, size);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
    ImGui::PushStyleColor(ImGuiCol_Border, Alpha(t.danger, 0.45f));
    bool r = ImGui::Button(label, size);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    PopPill();
    return r;
}

bool Checkbox(const char* label, bool* v) {
    const Theme& t = g_theme;
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x, h = 30.0f;
    bool clicked = ImGui::InvisibleButton(label, ImVec2(w, h));
    if (clicked) *v = !*v;
    bool hovered = ImGui::IsItemHovered();
    float k = Anim(ImGui::GetItemID(), *v);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    float fh = ImGui::GetFontSize();
    dl->AddText(ImVec2(p.x, p.y + (h - fh) * 0.5f), U32(hovered ? t.text : Mix(t.muted, t.text, k)), label, LabelEnd(label));

    float sw = 40.0f, sh = 22.0f;
    ImVec2 a(p.x + w - sw, p.y + (h - sh) * 0.5f), b(a.x + sw, a.y + sh);
    dl->AddRectFilled(a, b, U32(Mix(hovered ? Mix(t.raised, t.text, 0.08f) : t.raised, t.accent, k)), sh * 0.5f);
    float r = sh * 0.5f - 3.0f;
    dl->AddCircleFilled(ImVec2(a.x + sh * 0.5f + k * (sw - sh), a.y + sh * 0.5f), r, U32(Mix(t.faint, t.surface, k)));
    return clicked;
}

bool Tabs(const char* id, const char* const* items, int count, int* current) {
    const Theme& t = g_theme;
    // The control itself never fades with a page transition: only the content under it does.
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 1.0f);
    ImGui::PushID(id);
    float h = t.controlHeight, pad = 4.0f, total = pad * 2;
    for (int i = 0; i < count; i++) total += ImGui::CalcTextSize(items[i]).x + 28.0f;
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, ImVec2(p.x + total, p.y + h), U32(t.raised), h * 0.5f);

    float xs[32], ws[32];
    {
        float xx = p.x + pad;
        for (int i = 0; i < count && i < 32; i++) {
            float w = ImGui::CalcTextSize(items[i]).x + 28.0f;
            xs[i] = xx; ws[i] = w; xx += w;
        }
    }
    int sel = (*current >= 0 && *current < count) ? *current : 0;

    // Sliding selection pill: on change it travels from where it was, overshoots a touch and
    // settles back (easeOutBack) instead of jumping to the new tab.
    static const char* s_id = nullptr;
    static int s_sel = -1, s_count = -1;
    static float s_x = 0.0f, s_w = 0.0f, s_fromX = 0.0f, s_fromW = 0.0f;
    static double s_t0 = -1.0;
    const double now = ImGui::GetTime();
    const float dur = 0.28f;
    if (s_id != id || s_count != count) {
        s_id = id; s_count = count; s_sel = sel; s_t0 = -1.0;
        s_x = s_fromX = xs[sel]; s_w = s_fromW = ws[sel];
    } else if (s_sel != sel) {
        s_fromX = s_x; s_fromW = s_w; s_sel = sel; s_t0 = now;
    }
    if (s_t0 >= 0.0) {
        const float k = (float)((now - s_t0) / dur);
        if (k >= 1.0f) { s_t0 = -1.0; s_x = xs[sel]; s_w = ws[sel]; }
        else {
            const float c1 = 1.70158f, c3 = c1 + 1.0f;
            const float q = k - 1.0f;
            const float e = 1.0f + c3 * q * q * q + c1 * q * q;   // easeOutBack
            s_x = s_fromX + (xs[sel] - s_fromX) * e;
            s_w = s_fromW + (ws[sel] - s_fromW) * e;
        }
    } else { s_x = xs[sel]; s_w = ws[sel]; }
    dl->AddRectFilled(ImVec2(s_x, p.y + pad), ImVec2(s_x + s_w, p.y + h - pad), U32(t.primaryBg), (h - pad * 2) * 0.5f);

    bool changed = false;
    float x = p.x + pad;
    for (int i = 0; i < count; i++) {
        float w = ws[i];
        ImGui::SetCursorScreenPos(ImVec2(x, p.y + pad));
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("##tab", ImVec2(w, h - pad * 2)) && *current != i) { *current = i; changed = true; }
        bool hv = ImGui::IsItemHovered();
        ImGui::PopID();
        bool on = *current == i;
        float fh = ImGui::GetFontSize();
        dl->AddText(ImVec2(x + 14.0f, p.y + (h - fh) * 0.5f), U32(on ? t.primaryText : (hv ? t.text : t.muted)), items[i]);
        x += w;
    }
    ImGui::SetCursorScreenPos(p);
    ImGui::Dummy(ImVec2(total, h));
    ImGui::PopID();
    ImGui::PopStyleVar();
    if (changed) NotifyContentChanged();
    return changed;
}

// Label left, value right, then a thin track with a fill and a round knob drawn over ImGui's slider.
static bool SliderShell(const char* label, const char* valueText, float frac, bool (*draw)(const char*, void*), void* ud) {
    const Theme& t = g_theme;
    ImGui::PushID(label);
    float w = ImGui::GetContentRegionAvail().x;
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddText(p, U32(t.muted), label, LabelEnd(label));
    float vw = ImGui::CalcTextSize(valueText).x;
    dl->AddText(ImVec2(p.x + w - vw, p.y), U32(t.text), valueText);
    ImGui::Dummy(ImVec2(w, ImGui::GetFontSize()));

    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, 4.0f));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_SliderGrab, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0, 0, 0, 0));
    ImGui::SetNextItemWidth(w);
    bool changed = draw("##s", ud);
    bool active = ImGui::IsItemActive(), hovered = ImGui::IsItemHovered();
    ImGui::PopStyleColor(6);
    ImGui::PopStyleVar();

    ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    float cy = (a.y + b.y) * 0.5f, r = 7.0f;
    float x0 = a.x + r, x1 = b.x - r, kx = x0 + (x1 - x0) * (frac < 0 ? 0 : frac > 1 ? 1 : frac);
    dl->AddRectFilled(ImVec2(a.x, cy - 3), ImVec2(b.x, cy + 3), U32(t.raised), 3.0f);
    dl->AddRectFilled(ImVec2(a.x, cy - 3), ImVec2(kx, cy + 3), U32(t.accent), 3.0f);
    dl->AddCircleFilled(ImVec2(kx, cy), (active || hovered) ? r + 1.0f : r, U32(t.text));
    ImGui::PopID();
    return changed;
}

struct SF { float* v; float mn, mx; const char* fmt; };
struct SI { int* v; int mn, mx; const char* fmt; };

bool SliderFloat(const char* label, float* v, float min, float max, const char* fmt) {
    char buf[64]; snprintf(buf, sizeof buf, fmt, *v);
    SF d{ v, min, max, fmt };
    return SliderShell(label, buf, (*v - min) / (max - min),
        [](const char* id, void* u) { SF* s = (SF*)u; return ImGui::SliderFloat(id, s->v, s->mn, s->mx, s->fmt); }, &d);
}

bool SliderInt(const char* label, int* v, int min, int max, const char* fmt) {
    char buf[64]; snprintf(buf, sizeof buf, fmt, *v);
    SI d{ v, min, max, fmt };
    return SliderShell(label, buf, (float)(*v - min) / (float)(max - min),
        [](const char* id, void* u) { SI* s = (SI*)u; return ImGui::SliderInt(id, s->v, s->mn, s->mx, s->fmt); }, &d);
}

static void FieldLabel(const char* label) {
    ImGui::PushStyleColor(ImGuiCol_Text, g_theme.muted);
    ImGui::TextUnformatted(label, LabelEnd(label));
    ImGui::PopStyleColor();
}

static void PushField() {
    const Theme& t = g_theme;
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 10.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(14.0f, (t.controlHeight - ImGui::GetFontSize()) * 0.5f));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 12.0f);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, t.raised);
    ImGui::PushStyleColor(ImGuiCol_Button, t.raised);           // combo arrow area
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Mix(t.raised, t.text, 0.08f));
}
static void PopField() { ImGui::PopStyleColor(3); ImGui::PopStyleVar(3); }

bool Combo(const char* label, int* current, const char* const* items, int count) {
    FieldLabel(label);
    PushField();
    ImGui::PushID(label);
    ImGui::SetNextItemWidth(-FLT_MIN);
    bool r = ImGui::Combo("##c", current, items, count);
    ImGui::PopID();
    PopField();
    return r;
}

bool InputText(const char* label, char* buf, size_t bufSize, const char* hint) {
    FieldLabel(label);
    PushField();
    ImGui::PushID(label);
    ImGui::SetNextItemWidth(-FLT_MIN);
    bool r = hint ? ImGui::InputTextWithHint("##i", hint, buf, bufSize) : ImGui::InputText("##i", buf, bufSize);
    ImGui::PopID();
    PopField();
    return r;
}

bool ColorEdit(const char* label, float col[4]) {
    const Theme& t = g_theme;
    float w = ImGui::GetContentRegionAvail().x, h = 30.0f, sw = 40.0f;
    ImVec2 p = ImGui::GetCursorScreenPos();
    float fh = ImGui::GetFontSize();
    ImGui::GetWindowDrawList()->AddText(ImVec2(p.x, p.y + (h - fh) * 0.5f), U32(t.muted), label, LabelEnd(label));
    ImGui::SetCursorScreenPos(ImVec2(p.x + w - sw, p.y + (h - 22.0f) * 0.5f));
    ImGui::PushID(label);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 11.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2((sw - fh) * 0.5f, (22.0f - fh) * 0.5f));
    bool r = ImGui::ColorEdit4("##col", col, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel | ImGuiColorEditFlags_AlphaBar);
    ImGui::PopStyleVar(2);
    ImGui::PopID();
    ImGui::SetCursorScreenPos(p);
    ImGui::Dummy(ImVec2(w, h));
    return r;
}

void Pill(const char* text, PillKind kind) {
    const Theme& t = g_theme;
    ImVec4 ink = kind == PillKind::Ok ? t.positive : kind == PillKind::Warn ? t.warning : kind == PillKind::Danger ? t.danger : t.text;
    ImVec4 bg = kind == PillKind::Neutral ? t.raised : Mix(t.surface, ink, 0.16f);
    PushText(false, g_fontSize - 2.0f);
    ImVec2 ts = ImGui::CalcTextSize(text);
    ImVec2 p = ImGui::GetCursorScreenPos(), size(ts.x + 18.0f, 22.0f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, ImVec2(p.x + size.x, p.y + size.y), U32(bg), 11.0f);
    dl->AddText(ImVec2(p.x + 9.0f, p.y + (size.y - ts.y) * 0.5f), U32(ink), text);
    PopText();
    ImGui::Dummy(size);
}

void Stat(const char* label, const char* value, const char* caption) {
    const Theme& t = g_theme;
    ImGui::BeginGroup();
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 4.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, t.muted);
    ImGui::TextUnformatted(label);
    ImGui::PopStyleColor();
    PushText(true, 24.0f);
    ImGui::TextUnformatted(value);
    PopText();
    if (caption) {
        ImGui::PushStyleColor(ImGuiCol_Text, t.faint);
        PushText(false, g_fontSize - 2.0f);
        ImGui::TextUnformatted(caption);
        PopText();
        ImGui::PopStyleColor();
    }
    ImGui::PopStyleVar();
    ImGui::EndGroup();
}

void Progress(float fraction, float height) {
    const Theme& t = g_theme;
    float w = ImGui::GetContentRegionAvail().x;
    ImVec2 p = ImGui::GetCursorScreenPos();
    fraction = fraction < 0 ? 0 : fraction > 1 ? 1 : fraction;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + height), U32(t.raised), height * 0.5f);
    if (fraction > 0) dl->AddRectFilled(p, ImVec2(p.x + w * fraction, p.y + height), U32(t.accent), height * 0.5f);
    ImGui::Dummy(ImVec2(w, height));
}

// Fill {page}, {required} and {current} in a template.
static void Fill(char* out, size_t n, const char* tpl, const char* page, const char* req, const char* cur) {
    size_t o = 0;
    for (const char* p = tpl; *p && o + 1 < n; ) {
        const char* v = nullptr; size_t skip = 0;
        if (!strncmp(p, "{page}", 6)) { v = page; skip = 6; }
        else if (!strncmp(p, "{required}", 10)) { v = req; skip = 10; }
        else if (!strncmp(p, "{current}", 9)) { v = cur; skip = 9; }
        if (v) { while (*v && o + 1 < n) out[o++] = *v++; p += skip; }
        else out[o++] = *p++;
    }
    out[o] = 0;
}

bool LockedPage(const LockedPageText& L) {
    const Theme& t = g_theme;
    const char* page = L.page ? L.page : "This page";
    const char* req  = L.requiredPlan ? L.requiredPlan : "Normal";
    const char* cur  = L.currentPlan ? L.currentPlan : "Lite";
    auto text = [&](char* buf, size_t n, const char* given, const char* def) -> const char* {
        if (given && !*given) return nullptr;                 // "" hides the line
        Fill(buf, n, given ? given : def, page, req, cur);
        return buf;
    };
    char title[192], msg[384], curTag[96], reqTag[96], perksTitle[128], btn[96];
    const char* sTitle = text(title, sizeof title, L.title, "{page} is part of {required}");
    const char* sMsg   = text(msg, sizeof msg, L.message, "Your {current} plan doesn't include this page. Upgrade to {required} to unlock it.");
    const char* sCur   = text(curTag, sizeof curTag, L.currentTag, "{current} \xC2\xB7 your plan");
    const char* sReq   = text(reqTag, sizeof reqTag, L.requiredTag, "Needs {required}");
    const char* sPerks = text(perksTitle, sizeof perksTitle, L.perksTitle, "{required} also gets you");
    const char* sBtn   = text(btn, sizeof btn, L.button, "Upgrade to {required}");

    ImGui::PushID(page);
    float avail = ImGui::GetContentRegionAvail().x;
    float w = avail < 440.0f ? avail : 440.0f;
    ImGui::Dummy(ImVec2(0, 24.0f));
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (avail - w) * 0.5f);
    BeginCard("##locked", nullptr, w);

    // lock badge
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImVec2 c(p.x + 24.0f, p.y + 24.0f);
    dl->AddCircleFilled(c, 24.0f, U32(t.raised), 32);
    DrawLock(dl, c, 22.0f, U32(t.text));
    ImGui::Dummy(ImVec2(48.0f, 48.0f));
    Spacer(4.0f);

    if (sTitle) {
        PushText(true, 20.0f);
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(sTitle);
        ImGui::PopTextWrapPos();
        PopText();
    }
    if (sMsg) TextMuted("%s", sMsg);

    if (sCur || sReq) {
        Spacer(2.0f);
        if (sCur) Pill(sCur, PillKind::Neutral);
        if (sCur && sReq) ImGui::SameLine(0, 8.0f);
        if (sReq) Pill(sReq, PillKind::Ok);
    }

    if (L.perks && L.perkCount > 0) {
        Spacer(6.0f);
        if (sPerks) {
            ImGui::PushStyleColor(ImGuiCol_Text, t.muted);
            ImGui::TextUnformatted(sPerks);
            ImGui::PopStyleColor();
        }
        for (int i = 0; i < L.perkCount; i++) {
            ImVec2 q = ImGui::GetCursorScreenPos();
            float cy = q.y + ImGui::GetFontSize() * 0.5f;
            dl->AddLine(ImVec2(q.x + 1.0f, cy), ImVec2(q.x + 5.0f, cy + 4.0f), U32(t.accent), 2.0f);
            dl->AddLine(ImVec2(q.x + 5.0f, cy + 4.0f), ImVec2(q.x + 12.0f, cy - 4.0f), U32(t.accent), 2.0f);
            ImGui::SetCursorScreenPos(ImVec2(q.x + 22.0f, q.y));
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextUnformatted(L.perks[i]);
            ImGui::PopTextWrapPos();
        }
    }

    bool clicked = false;
    if (sBtn) {
        Spacer(8.0f);
        clicked = Button(sBtn, ImVec2(-FLT_MIN, 0));
    }
    EndCard();
    ImGui::PopID();
    return clicked;
}

bool LockedPage(const char* page, const char* requiredPlan, const char* currentPlan,
                const char* const* perks, int perkCount, const char* buttonLabel) {
    LockedPageText L;
    L.page = page; L.requiredPlan = requiredPlan; L.currentPlan = currentPlan;
    L.perks = perks; L.perkCount = perkCount; L.button = buttonLabel;
    return LockedPage(L);
}

bool DrawBody(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 tint, ImVec2* outMin, ImVec2* outMax) {
#if IMGUI_VERSION_NUM >= 19200
    if (g_bodyRect < 0) return false;
    ImFontAtlas* atlas = ImGui::GetIO().Fonts;
    ImFontAtlasRect r;
    if (!atlas->GetCustomRect(g_bodyRect, &r)) return false;   // UVs change when the atlas grows: fetch every frame
    float aspect = (float)rvn_body_w / (float)rvn_body_h, w = b.x - a.x, h = b.y - a.y;
    if (w / h > aspect) { float nw = h * aspect; a.x += (w - nw) * 0.5f; b.x = a.x + nw; }
    else                { float nh = w / aspect; a.y += (h - nh) * 0.5f; b.y = a.y + nh; }
    dl->AddImage(atlas->TexRef, a, b, r.uv0, r.uv1, tint);
    if (outMin) *outMin = a;
    if (outMax) *outMax = b;
    return true;
#else
    (void)dl; (void)a; (void)b; (void)tint; (void)outMin; (void)outMax;
    return false;
#endif
}

// ---------- previews ----------

void CenteredText(const char* text, const ImVec4* color)
{
    const float w = ImGui::GetContentRegionAvail().x;
    const float tw = ImGui::CalcTextSize(text).x;
    const float x = ImGui::GetCursorPosX() + (w - tw) * 0.5f;
    ImGui::SetCursorPosX(x);
    if (color) ImGui::TextColored(*color, "%s", text); else ImGui::TextUnformatted(text);
}

bool EspPreview(const char* name, int health, int distance, bool zombie,
                const EspPreviewStyle& st, float height, const char* caption)
{
    ImDrawList* dl = ImGui::GetWindowDrawList();
    // Width from the WINDOW, not the content region: a scrollbar shrinks the content region, and a
    // canvas centred in it then sits off-centre in the window - which reads as padding on one side.
    const float  ww = ImGui::GetWindowWidth();
    const float  padL = g_theme.pad;
    const ImVec2 wpos = ImGui::GetWindowPos();
    const ImVec2 o(wpos.x + padL, ImGui::GetCursorScreenPos().y);
    const float  w = ww - padL * 2.0f;
    ImGui::Dummy(ImVec2(ImGui::GetContentRegionAvail().x, height));

    const ImVec2 b0 = o, b1(o.x + w, o.y + height);

    // Ask for a rect with the silhouette's own aspect ratio, centred: DrawBody draws during the
    // call, so a rect shifted afterwards moves the box but not the figure.
    const float aspect = 256.0f / 645.0f;
    const float availH = height * 0.94f;
    float bodyH = availH, bodyW = bodyH * aspect;
    if (bodyW > w * 0.92f) { bodyW = w * 0.92f; bodyH = bodyW / aspect; }
    const float bx = (b0.x + b1.x) * 0.5f - bodyW * 0.5f;
    const float by = b0.y + (height - bodyH) * 0.5f;

    const ImU32 tint = ImGui::GetColorU32(zombie ? ImVec4(0.38f, 0.40f, 0.36f, 1.0f)
                                                 : ImVec4(0.36f, 0.38f, 0.44f, 1.0f));
    ImVec2 f0, f1;
    bool haveImage = DrawBody(dl, ImVec2(bx, by), ImVec2(bx + bodyW, by + bodyH), tint, &f0, &f1);
    if (!haveImage) {
        const float fh = bodyH, fw = fh * 0.36f;
        f0 = ImVec2((b0.x + b1.x) * 0.5f - fw * 0.5f, by);
        f1 = ImVec2(f0.x + fw, f0.y + fh);
        dl->AddRectFilled(f0, f1, tint, fw * 0.5f);
    }

    auto J = [&](float x, float y) {
        return ImVec2(f0.x + x * (f1.x - f0.x), f0.y + y * (f1.y - f0.y));
    };
    const ImVec2 head = J(0.50f, 0.08f), neck = J(0.50f, 0.16f), chest = J(0.50f, 0.25f);
    const ImVec2 pelvis = J(0.50f, 0.52f);
    const ImVec2 shL = J(0.26f, 0.20f), shR = J(0.74f, 0.20f);
    const ImVec2 elL = J(0.18f, 0.37f), elR = J(0.82f, 0.37f);
    const ImVec2 haL = J(0.10f, 0.53f), haR = J(0.90f, 0.53f);
    const ImVec2 hiL = J(0.38f, 0.53f), hiR = J(0.62f, 0.53f);
    const ImVec2 knL = J(0.36f, 0.75f), knR = J(0.64f, 0.75f);
    const ImVec2 ftL = J(0.34f, 0.93f), ftR = J(0.66f, 0.93f);

    const float th = st.thickness;
    const ImU32 boxU  = ImGui::GetColorU32(st.boxColor);
    const ImU32 skelU = ImGui::GetColorU32(st.skeletonColor);
    const ImU32 snapU = ImGui::GetColorU32(st.snapColor);
    const float pad = 4.0f + th * 2.0f;

    if (st.snapline) {
        dl->AddLine(ImVec2(b0.x + w * 0.5f, b1.y - 2.0f),
                    ImVec2((f0.x + f1.x) * 0.5f, f1.y), snapU, th);
    }
    if (st.skeleton) {
        const float sth = (st.skeletonThickness > 0.0f) ? st.skeletonThickness : th;
        auto L = [&](const ImVec2& a, const ImVec2& b) { dl->AddLine(a, b, skelU, sth); };
        L(head, neck); L(neck, chest); L(chest, pelvis);
        L(neck, shL); L(neck, shR);
        L(shL, elL); L(elL, haL);
        L(shR, elR); L(elR, haR);
        L(pelvis, hiL); L(hiL, knL); L(knL, ftL);
        L(pelvis, hiR); L(hiR, knR); L(knR, ftR);
    }
    if (st.box) {
        dl->AddRect(ImVec2(f0.x - pad, f0.y - pad * 1.7f), ImVec2(f1.x + pad, f1.y + pad),
                    boxU, 0.0f, 0, th);
    }
    if (st.healthBar) {
        const float frac = (st.healthMax > 0)
                         ? (st.health < 0 ? 0.0f : (st.health > st.healthMax ? 1.0f : (float)st.health / (float)st.healthMax)) : 0.0f;
        const ImVec2 h0(f0.x - pad - 8.0f, f0.y - pad * 0.6f);
        const ImVec2 h1(f0.x - pad - 4.0f, f1.y + pad * 0.4f);
        dl->AddRectFilled(ImVec2(h0.x - 1, h0.y - 1), ImVec2(h1.x + 1, h1.y + 1),
                          IM_COL32(0, 0, 0, 190));
        const float top = h1.y - (h1.y - h0.y) * frac;
        dl->AddRectFilled(ImVec2(h0.x, top), h1,
                          ImGui::GetColorU32(ImVec4(1.0f - frac, 0.25f + frac * 0.6f, 0.30f, 1.0f)));
        if (st.health < st.healthMax) {
            char hp[16];
            snprintf(hp, sizeof(hp), "%d", st.health);
            const ImVec2 ts = ImGui::CalcTextSize(hp);
            dl->AddText(ImVec2(h0.x - ts.x - 4.0f, top - ts.y * 0.5f),
                        ImGui::GetColorU32(g_theme.muted), hp);
        }
    }
    if (st.label) {
        char text[96];
        snprintf(text, sizeof(text), "%s [%dm]", name && name[0] ? name : (zombie ? "Zombie" : "Player"),
                 distance);
        const ImVec2 ts = ImGui::CalcTextSize(text);
        const float lx = (f0.x + f1.x - ts.x) * 0.5f;
        const float ly = f0.y - pad * 1.7f - ts.y - 4.0f;
        dl->AddText(ImVec2(lx + 1, ly + 1), IM_COL32(0, 0, 0, 190), text);
        dl->AddText(ImVec2(lx, ly), IM_COL32(255, 255, 255, 235), text);
    }

    ImGui::Dummy(ImVec2(0, 2));
    char cap[96];
    snprintf(cap, sizeof(cap), "%s", caption ? caption : "");
    if (!caption) snprintf(cap, sizeof(cap), "%d HP - %d m", health, distance);
    CenteredText(cap, &g_theme.muted);
    return haveImage;
}

// ---------- content transitions ----------

static double g_contentChangedAt = -1000.0;

void NotifyContentChanged() { g_contentChangedAt = ImGui::GetTime(); }

ContentTransition ContentAnim(float duration, float distance)
{
    ContentTransition out;
    const float t = (float)(ImGui::GetTime() - g_contentChangedAt);
    if (t < 0.0f || t >= duration) return out;          // steady state: alpha 1, no offset
    const float k = t / duration;
    // Ease in-out cubic: starts and ends at rest, which reads smoother than a hard ease-out.
    const float ease = (k < 0.5f) ? (4.0f * k * k * k) : (1.0f - powf(-2.0f * k + 2.0f, 3.0f) * 0.5f);
    // Never below 70%: a fade from zero blanked the page for a frame and read as a flicker
    // off/on. Dimming from 70% while it rises is a transition without a blink.
    out.alpha = 0.70f + 0.30f * ease;
    out.offsetY = distance * (1.0f - ease);
    return out;
}

} // namespace rvn
