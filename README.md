# rvn_ui: a Revenant-style UI kit for Dear ImGui

![Revenant theme](docs/preview-revenant.png)

| Visuals + ESP preview | Locked page |
|---|---|
| ![Visuals](docs/preview-visuals-dark.png) | ![Locked](docs/preview-locked-light.png) |

Three files: `rvn_ui.h`, `rvn_ui.cpp` and `rvn_body_data.h` (the built-in body silhouette). They give every program the same website look
(your site's light and dark schemes, plus true black + mint and neon purple) with ready-made windows, cards, buttons, toggles, tabs and sliders.
Tested with Dear ImGui 1.93 (master); works with 1.90 or newer.

## Add it to a program
1. The program must already run Dear ImGui (any backend: DX9/11/12, OpenGL, Vulkan...).
2. Copy `rvn_ui.h`, `rvn_ui.cpp` and `rvn_body_data.h` into the project and add the `.cpp` to the build.
3. Once at startup, right after `ImGui::CreateContext()`:
   ```cpp
   #include "rvn_ui.h"
   rvn::Setup(rvn::Revenant(), "fonts/Inter-Regular.ttf", "fonts/Inter-SemiBold.ttf", 15.0f);
   ```
   (Pass `nullptr` for the fonts to use ImGui's built-in font. Inter TTFs: https://github.com/rsms/inter/releases)
4. Every frame, between `ImGui::NewFrame()` and `ImGui::Render()`, draw with the kit. See `example.cpp`.

To share one copy between many programs instead of copying, keep the kit in its own git repo and add it
to each project as a submodule (or build it as a static library next to imgui).

## The pieces
| Layout | |
|---|---|
| `BeginApp(brand, pages, n, &page, size, &open)` / `EndApp()` | Website layout: sidebar with logo + nav, padded content area |
| `BeginWindow(title, size, &open)` / `EndWindow()` | Small styled window with a header and close button (height 0 = auto) |
| `BeginCard(id, title)` / `EndCard()` | Rounded card that sizes to its content |
| `Columns(n)` / `NextColumn()` / `EndColumns()` | Cards side by side |
| `PageTitle`, `Heading`, `TextMuted`, `Spacer`, `Separator` | Text and spacing |

| Widgets | |
|---|---|
| `Button`, `GhostButton`, `DangerButton` | Filled, outlined and red pill buttons |
| `Checkbox(label, &bool)` | Animated switch, label on the left |
| `Tabs(id, items, n, &current)` | Segmented tabs |
| `SliderFloat`, `SliderInt` | Label + value on top, thin track with knob |
| `Combo`, `InputText`, `ColorEdit` | Fields with the label above |
| `Pill(text, kind)`, `Stat(label, value, caption)`, `Progress(frac)` | Status chips, big numbers, bars |

Always call `EndApp()` / `EndWindow()` even if `Begin...` returned false, same as `ImGui::End()`.

## Change the look
Presets: `rvn::Revenant()` (the site's light look), `rvn::RevenantDark()` (the site's dark mode), `rvn::TasteDark()`, `rvn::ProMax()`.
`rvn::SetTheme(rvn::RevenantDark())` switches at runtime. To make your own, copy a theme and edit its colours:
```cpp
rvn::Theme t = rvn::TasteDark();
t.accent = ImVec4(1.0f, 0.35f, 0.35f, 1.0f);  // red instead of mint
t.radiusWindow = 12.0f;
rvn::SetTheme(t);
```
Every widget reads the theme, so changing it once restyles all programs that use the kit.

## Body silhouette
`rvn::DrawBody(drawList, min, max, colour)` draws a full-body front silhouette, tinted any colour and fitted
inside the rectangle. `Setup()` packs it into ImGui's font texture, so it works with every backend and needs
no image files (ImGui 1.92+; call `Setup()` before the first frame). `example.cpp` uses it for the ESP preview
on the Visuals page, with the skeleton joints measured on the image.

Image: "Green man shadow" by Mikael Häggström, CC0 1.0 (public domain), via Wikimedia Commons
(https://commons.wikimedia.org/wiki/File:Green_man_shadow.png). No credit required.

## Lite / Normal pages
Pages a plan doesn't include get a lock in the sidebar and a ready-made "upgrade" page:
```cpp
const bool locked[] = { false, plan == Plan::Lite, false, false };       // one entry per page
if (rvn::BeginApp("Revenant", pages, 4, &page, size, &open, locked)) {
    if (page == 1 && locked[1]) {
        const char* perks[] = { "Visuals with live preview", "Custom colours for every overlay" };
        if (rvn::LockedPage("Visuals", "Normal", "Lite", perks, 2)) { /* open upgrade link */ }
    }
    else if (page == 1) DrawVisualsPage();
}
rvn::EndApp();
```
Every line of the locked page can be changed. Fill a `rvn::LockedPageText`: fields you leave out use the default
wording, `""` hides that line, anything else replaces it. `{page}`, `{required}` and `{current}` work inside your text.
```cpp
rvn::LockedPageText L;
L.page = "Aim";  L.requiredPlan = "Pro";  L.currentPlan = "Lite";
L.title = "Aim needs {required}";
L.message = "Upgrade from {current} to {required} to use aim settings.";
L.perks = perks;  L.perkCount = 2;
L.button = "Get {required}";
L.currentTag = "";            // hide the "your plan" tag
if (rvn::LockedPage(L)) { /* open upgrade link */ }
```
Locking the page only hides the menu: the feature itself must also check the plan where it runs.
