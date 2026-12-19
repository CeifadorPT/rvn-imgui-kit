// rvn_ui.h - Revenant UI kit for Dear ImGui (1.90+).
// Drop rvn_ui.h + rvn_ui.cpp into any project that already runs ImGui (any backend),
// call rvn::Setup() once after ImGui::CreateContext(), then build windows from these pieces.
#pragma once
#include "imgui.h"

namespace rvn {

// ---------- theme ----------
struct Theme {
    ImVec4 ground;       // window background
    ImVec4 surface;      // cards
    ImVec4 raised;       // controls, nested panels
    ImVec4 border;       // hairlines
    ImVec4 text;         // primary text
    ImVec4 muted;        // secondary text
    ImVec4 faint;        // meta text
    ImVec4 accent;       // the one data colour: toggles on, slider fill, active nav mark
    ImVec4 positive;     // "running" / "working" status
    ImVec4 warning;
    ImVec4 danger;
    ImVec4 primaryBg;    // filled button
    ImVec4 primaryText;
    float  radiusWindow = 20.0f;
    float  radiusCard   = 16.0f;
    float  radiusControl = 999.0f; // pills; ImGui clamps to half the height
    float  pad          = 22.0f;   // card / content padding
    float  gap          = 14.0f;   // space between blocks
    float  controlHeight = 34.0f;
    float  sidebarWidth = 200.0f;
};

Theme Revenant();     // revenantcheats.store light (the site's default)
Theme RevenantDark(); // revenantcheats.store dark mode
Theme TasteDark();    // true black + mint (the Taste redesign)
Theme ProMax();       // neon purple + rose

// fontRegular / fontBold: paths to .ttf files (e.g. Inter-Regular.ttf, Inter-SemiBold.ttf).
// Pass nullptr to keep ImGui's built-in font. Call before the first frame.
void Setup(const Theme& theme, const char* fontRegular = nullptr, const char* fontBold = nullptr, float fontSize = 15.0f);
void SetTheme(const Theme& theme);   // swap themes at runtime
const Theme& T();

// ---------- layout ----------
// A website-style window: sidebar with brand + nav on the left, padded content on the right.
// Always pair with EndApp(), whatever BeginApp() returns.
//   static int page = 0;
//   const char* pages[] = { "Aim", "Visuals", "Misc", "Settings" };
//   if (rvn::BeginApp("Revenant", pages, 4, &page)) { ... }
//   rvn::EndApp();
// lockedPages (optional, pageCount entries): pages marked true get a small lock in the sidebar.
bool BeginApp(const char* brand, const char* const* pages, int pageCount, int* currentPage,
              ImVec2 size = ImVec2(900, 560), bool* open = nullptr, const bool* lockedPages = nullptr);
void EndApp();

// A plain styled window with a header row and an optional close button. Pair with EndWindow().
bool BeginWindow(const char* title, ImVec2 size = ImVec2(420, 0), bool* open = nullptr, bool noScroll = false);
void EndWindow();

// A rounded card that sizes to its contents. width 0 = fill the row; use rvn::Columns for side by side.
void BeginCard(const char* id, const char* title = nullptr, float width = 0.0f);
void EndCard();

// Side-by-side cards: Columns(2) then NextColumn() between cards, EndColumns() after.
void Columns(int count);
void NextColumn();
void EndColumns();

void PageTitle(const char* title, const char* subtitle = nullptr);
void Heading(const char* text);
void TextMuted(const char* fmt, ...) IM_FMTARGS(1);
void Spacer(float h = -1.0f);  // -1 = theme gap
void Separator();

// ---------- widgets ----------
bool Button(const char* label, ImVec2 size = ImVec2(0, 0));       // filled pill (primary)
bool GhostButton(const char* label, ImVec2 size = ImVec2(0, 0));  // outlined pill
bool DangerButton(const char* label, ImVec2 size = ImVec2(0, 0));
bool Checkbox(const char* label, bool* v);                        // switch-style toggle, label left
bool Tabs(const char* id, const char* const* items, int count, int* current); // segmented control
bool SliderFloat(const char* label, float* v, float min, float max, const char* fmt = "%.1f");
bool SliderInt(const char* label, int* v, int min, int max, const char* fmt = "%d");
bool Combo(const char* label, int* current, const char* const* items, int count);
bool InputText(const char* label, char* buf, size_t bufSize, const char* hint = nullptr);
bool ColorEdit(const char* label, float col[4]);

enum class PillKind { Neutral, Ok, Warn, Danger };
void Pill(const char* text, PillKind kind = PillKind::Neutral);
void Stat(const char* label, const char* value, const char* caption = nullptr);
void Progress(float fraction, float height = 6.0f);

// ---------- plan gate ----------
// Full-page template for a page the user's subscription doesn't include.
// Every field is optional: nullptr = default text below, "" = hide that line, anything else = your text.
// {page}, {required} and {current} in the defaults are filled from the first three fields.
struct LockedPageText {
    const char* page         = nullptr;  // "This page"
    const char* requiredPlan = nullptr;  // "Normal"
    const char* currentPlan  = nullptr;  // "Lite"
    const char* title        = nullptr;  // "{page} is part of {required}"
    const char* message      = nullptr;  // "Your {current} plan doesn't include this page. Upgrade to {required} to unlock it."
    const char* currentTag   = nullptr;  // "{current} · your plan"
    const char* requiredTag  = nullptr;  // "Needs {required}"
    const char* perksTitle   = nullptr;  // "{required} also gets you"
    const char* const* perks = nullptr;  // list of lines with a check mark; none = no list
    int         perkCount    = 0;
    const char* button       = nullptr;  // "Upgrade to {required}"
};
// Returns true when the button is clicked.
//   rvn::LockedPageText L;
//   L.page = "Aim"; L.requiredPlan = "Pro"; L.button = "Get Pro";
//   if (rvn::LockedPage(L)) OpenUpgrade();
bool LockedPage(const LockedPageText& text);
// Short form, same as setting those fields.
bool LockedPage(const char* page, const char* requiredPlan, const char* currentPlan,
                const char* const* perks = nullptr, int perkCount = 0, const char* buttonLabel = nullptr);
void DrawLock(ImDrawList* dl, ImVec2 center, float size, ImU32 col);   // the lock glyph on its own, centred on `center`

// ---------- body silhouette (ImGui 1.92+) ----------
// A full-body front silhouette (CC0) packed into ImGui's font texture by Setup(), so it works with
// any backend and needs no image files. Draws it tinted, fitted and centred inside [min, max].
// outMin/outMax receive the rectangle actually covered by the figure. Returns false on ImGui < 1.92.
bool DrawBody(ImDrawList* dl, ImVec2 min, ImVec2 max, ImU32 tint, ImVec2* outMin = nullptr, ImVec2* outMax = nullptr);

// ---------- previews ----------

// One line of text centred horizontally in the current window, at the cursor. The kit's own window
// title is left-aligned, so a window that wants its heading centred (a preview panel, a dialog)
// hides the title with "##" and calls this instead.
void CenteredText(const char* text, const ImVec4* color = nullptr);

// What an ESP will draw, for showing beside the settings that control it. Everything is optional and
// read from the style, so the caller decides which of these the overlay actually does.
struct EspPreviewStyle {
    bool  box       = true;
    bool  skeleton  = true;
    bool  label     = true;          // "Name [42m]" above the box
    bool  snapline  = false;
    bool  healthBar = false;         // vertical bar on the left edge of the box
    bool  dead      = false;         // draws the figure desaturated, as a corpse
    float thickness = 1.5f;          // box outline
    float skeletonThickness = 1.5f;  // separate: the overlay tunes these independently
    int   health    = 72;
    int   healthMax = 100;
    ImVec4 boxColor      = ImVec4(0.584f, 0.643f, 0.988f, 1.0f);
    ImVec4 skeletonColor = ImVec4(0.74f, 0.83f, 0.95f, 1.0f);
    ImVec4 snapColor     = ImVec4(0.584f, 0.643f, 0.988f, 0.70f);
};

// The body silhouette with the box, skeleton and label drawn on it, and a caption underneath:
// "health HP - distance m". Fills `height` of the current window's width, centred, with no panel of
// its own - it is drawn straight over whatever is behind it, like the ESP itself.
// Returns false when the silhouette is unavailable (ImGui < 1.92), in which case a plain figure is
// drawn instead so the box and skeleton still read.
bool EspPreview(const char* name, int health, int distance, bool zombie,
                const EspPreviewStyle& style, float height, const char* caption = nullptr);

// ---------- content transitions ----------

// Fires when BeginApp's page or a Tabs row changes selection. Both call it themselves.
void NotifyContentChanged();

// How far into a fade+rise the content is. Wrap a page body in:
//     const rvn::ContentTransition tr = rvn::ContentAnim();
//     ImGui::PushStyleVar(ImGuiStyleVar_Alpha, tr.alpha);
//     ImGui::SetCursorPosY(ImGui::GetCursorPosY() + tr.offsetY);
//     ... page ...
//     ImGui::PopStyleVar();
struct ContentTransition { float alpha = 1.0f; float offsetY = 0.0f; };
ContentTransition ContentAnim(float duration = 0.24f, float distance = 5.0f);

} // namespace rvn
