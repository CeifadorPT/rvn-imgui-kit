// example.cpp - how a program uses the kit. Call DrawMenu() once per frame,
// between ImGui::NewFrame() and ImGui::Render(), in any ImGui project.
#include "rvn_ui.h"
#include <cstdio>

// Call once at startup, right after ImGui::CreateContext() and before the first frame:
//   rvn::Setup(rvn::Revenant(), "fonts/Inter-Regular.ttf", "fonts/Inter-SemiBold.ttf", 15.0f);

struct Settings {
    bool  enabled = true, showFps = false, streamProof = true, sounds = false;
    float scale = 1.0f, opacity = 0.85f;
    int   fpsCap = 144, mode = 0, theme = 0, corner = 1;
    float color[4] = { 0.584f, 0.643f, 0.988f, 1.0f }; // the site's --accent #95A4FC
    char  name[32] = "nightowl";
};
static Settings S;

// Subscription tiers. Pages that need Normal show rvn::LockedPage() on Lite.
enum class Plan { Lite, Normal };
static Plan plan = Plan::Lite;   // set this from the key/licence check

// ---------- Visuals: menu settings + a live preview on a dummy figure ----------
struct Visuals {
    bool  box = true, skeleton = true, health = true, name = true, distance = true, snapline = false;
    int   boxStyle = 0;                 // 0 = full, 1 = corners
    int   maxDistance = 300;
    float thickness = 1.5f;
    float boxCol[4]      = { 0.584f, 0.643f, 0.988f, 1.0f };
    float skeletonCol[4] = { 1.0f, 1.0f, 1.0f, 0.9f };
    float nameCol[4]     = { 1.0f, 1.0f, 1.0f, 1.0f };
    float snapCol[4]     = { 0.584f, 0.643f, 0.988f, 0.7f };
};
static Visuals V;

// Fake target shown in the preview. Replace with real values later.
struct PreviewTarget { const char* name = "Player"; int health = 72, maxHealth = 100; int distance = 42; };
static PreviewTarget P;

static ImU32 Col(const float c[4]) { return ImGui::ColorConvertFloat4ToU32(ImVec4(c[0], c[1], c[2], c[3])); }

static void DrawVisualsPage() {
    rvn::PageTitle("Visuals", "The preview on the right updates as you change things.");
    rvn::Columns(2);
    rvn::BeginCard("##esp", "Players");
    rvn::Checkbox("Box", &V.box);
    if (V.box) { const char* styles[] = { "Full", "Corners" }; rvn::Tabs("boxstyle", styles, 2, &V.boxStyle); rvn::Spacer(2); }
    rvn::Checkbox("Skeleton", &V.skeleton);
    rvn::Checkbox("Health bar", &V.health);
    rvn::Checkbox("Name", &V.name);
    rvn::Checkbox("Distance", &V.distance);
    rvn::Checkbox("Snapline", &V.snapline);
    rvn::EndCard();
    rvn::NextColumn();
    rvn::BeginCard("##espcol", "Colours");
    rvn::ColorEdit("Box", V.boxCol);
    rvn::ColorEdit("Skeleton", V.skeletonCol);
    rvn::ColorEdit("Name & distance", V.nameCol);
    rvn::ColorEdit("Snapline", V.snapCol);
    rvn::Spacer(2);
    rvn::SliderFloat("Line thickness", &V.thickness, 1.0f, 3.0f, "%.1f px");
    rvn::SliderInt("Max distance", &V.maxDistance, 50, 1000, "%d m");
    rvn::EndCard();
    rvn::EndColumns();
}

// Draws the body silhouette in a w x h area at the cursor, then the enabled overlays on top of it.
static void DrawEspPreview(float w, float h) {
    const rvn::Theme& t = rvn::T();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 o = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2(w, h));

    // scene: a flat backdrop with a floor line
    dl->AddRectFilled(o, ImVec2(o.x + w, o.y + h), ImGui::GetColorU32(ImVec4(0.10f, 0.11f, 0.13f, 1.0f)), 14.0f);
    dl->AddRectFilled(ImVec2(o.x, o.y + h * 0.80f), ImVec2(o.x + w, o.y + h), ImGui::GetColorU32(ImVec4(0.14f, 0.15f, 0.17f, 1.0f)), 14.0f, ImDrawFlags_RoundCornersBottom);

    // the figure: the silhouette image, fitted into the middle of the scene
    ImVec2 f0, f1;
    ImU32 body = ImGui::GetColorU32(ImVec4(0.42f, 0.44f, 0.50f, 1.0f));
    bool haveImage = rvn::DrawBody(dl, ImVec2(o.x, o.y + h * 0.12f), ImVec2(o.x + w, o.y + h * 0.90f), body, &f0, &f1);
    if (!haveImage) { float fh = h * 0.78f, fw = fh * 0.40f; f0 = ImVec2(o.x + (w - fw) * 0.5f, o.y + h * 0.12f); f1 = ImVec2(f0.x + fw, f0.y + fh); }
    float fw = f1.x - f0.x, fh = f1.y - f0.y;
    auto J = [&](float x, float y) { return ImVec2(f0.x + x * fw, f0.y + y * fh); };

    // joints, measured on the silhouette image (0..1 of its width and height)
    ImVec2 neck = J(0.50f, 0.135f), chest = J(0.50f, 0.22f), pelvis = J(0.50f, 0.52f);
    ImVec2 shL = J(0.27f, 0.195f), shR = J(0.73f, 0.195f), elL = J(0.19f, 0.37f), elR = J(0.81f, 0.37f);
    ImVec2 haL = J(0.10f, 0.53f), haR = J(0.90f, 0.53f), hiL = J(0.38f, 0.53f), hiR = J(0.62f, 0.53f);
    ImVec2 knL = J(0.36f, 0.75f), knR = J(0.64f, 0.75f), ftL = J(0.35f, 0.93f), ftR = J(0.65f, 0.93f);
    float hr = fw * 0.14f;
    ImVec2 head(neck.x, neck.y - hr);   // head circle sits on the neck joint, so it joins the neck bone

    if (!haveImage) {   // ImGui < 1.92: a simple drawn figure instead of the image
        float limb = fw * 0.14f;
        ImVec2 torso[] = { J(0.30f, 0.18f), J(0.70f, 0.18f), J(0.62f, 0.55f), J(0.38f, 0.55f) };
        dl->AddConvexPolyFilled(torso, 4, body);
        dl->AddCircleFilled(head, hr, body, 24);
        const ImVec2 limbs[][2] = { {neck, head}, {shL, elL}, {elL, haL}, {shR, elR}, {elR, haR}, {hiL, knL}, {knL, ftL}, {hiR, knR}, {knR, ftR} };
        for (auto& l : limbs) { dl->AddLine(l[0], l[1], body, limb); dl->AddCircleFilled(l[1], limb * 0.5f, body); }
    }

    // bounds used by every overlay
    ImVec2 b0(f0.x - 4.0f, f0.y - 4.0f), b1(f1.x + 4.0f, f1.y + 4.0f);
    float cx = (f0.x + f1.x) * 0.5f;
    float th = V.thickness;
    ImU32 outline = IM_COL32(0, 0, 0, 180);

    // the snapline stops under the distance label instead of running through it
    float snapEnd = b1.y + (V.distance ? ImGui::GetFontSize() + 8.0f : 0.0f);
    if (V.snapline) dl->AddLine(ImVec2(o.x + w * 0.5f, o.y + h - 2.0f), ImVec2(cx, snapEnd), Col(V.snapCol), th);

    if (V.skeleton) {
        ImU32 sc = Col(V.skeletonCol);
        const ImVec2 bones[][2] = { {neck, chest}, {chest, pelvis}, {neck, shL}, {neck, shR}, {shL, elL}, {elL, haL}, {shR, elR}, {elR, haR},
                                    {pelvis, hiL}, {pelvis, hiR}, {hiL, knL}, {knL, ftL}, {hiR, knR}, {knR, ftR} };
        for (auto& b : bones) dl->AddLine(b[0], b[1], sc, th);
        dl->AddCircle(head, hr, sc, 24, th);
    }

    if (V.box) {
        ImU32 bc = Col(V.boxCol);
        if (V.boxStyle == 0) {
            dl->AddRect(ImVec2(b0.x - 1, b0.y - 1), ImVec2(b1.x + 1, b1.y + 1), outline, 0, 0, th + 2.0f);
            dl->AddRect(b0, b1, bc, 0, 0, th);
        } else {
            float lx = (b1.x - b0.x) * 0.28f, ly = (b1.y - b0.y) * 0.16f;
            const ImVec2 corners[][3] = {
                { ImVec2(b0.x, b0.y + ly), b0, ImVec2(b0.x + lx, b0.y) }, { ImVec2(b1.x - lx, b0.y), ImVec2(b1.x, b0.y), ImVec2(b1.x, b0.y + ly) },
                { ImVec2(b0.x, b1.y - ly), ImVec2(b0.x, b1.y), ImVec2(b0.x + lx, b1.y) }, { ImVec2(b1.x - lx, b1.y), b1, ImVec2(b1.x, b1.y - ly) } };
            for (auto& k : corners) { dl->AddPolyline(k, 3, outline, 0, th + 2.0f); dl->AddPolyline(k, 3, bc, 0, th); }
        }
    }

    if (V.health) {
        float frac = (float)P.health / (float)P.maxHealth;
        ImVec2 h0(b0.x - 8.0f, b0.y), h1(b0.x - 4.0f, b1.y);
        dl->AddRectFilled(ImVec2(h0.x - 1, h0.y - 1), ImVec2(h1.x + 1, h1.y + 1), outline);
        ImVec4 hc = ImVec4(1.0f - frac, 0.25f + frac * 0.6f, 0.30f, 1.0f);      // red -> green
        dl->AddRectFilled(ImVec2(h0.x, h1.y - (h1.y - h0.y) * frac), h1, ImGui::GetColorU32(hc));
        char hp[8]; snprintf(hp, sizeof hp, "%d", P.health);
        ImVec2 ts = ImGui::CalcTextSize(hp);
        dl->AddText(ImVec2(h0.x - ts.x - 4.0f, h1.y - (h1.y - h0.y) * frac - ts.y * 0.5f), ImGui::GetColorU32(t.muted), hp);
    }

    ImU32 nc = Col(V.nameCol);
    if (V.name) {
        ImVec2 ts = ImGui::CalcTextSize(P.name);
        ImVec2 tp(cx - ts.x * 0.5f, b0.y - ts.y - 4.0f);
        dl->AddText(ImVec2(tp.x + 1, tp.y + 1), outline, P.name);
        dl->AddText(tp, nc, P.name);
    }
    if (V.distance) {
        char d[16]; snprintf(d, sizeof d, "%d m", P.distance);
        ImVec2 ts = ImGui::CalcTextSize(d);
        ImVec2 tp(cx - ts.x * 0.5f, b1.y + 4.0f);
        dl->AddText(ImVec2(tp.x + 1, tp.y + 1), outline, d);
        dl->AddText(tp, nc, d);
    }
}

void DrawMenu(bool* open) {
    static int page = 0;
    const char* pages[] = { "General", "Visuals", "Hotkeys", "Account" };

    const bool lite = plan == Plan::Lite;
    const bool locked[] = { false, lite, false, false };   // Visuals needs Normal

    if (rvn::BeginApp("Revenant", pages, 4, &page, ImVec2(860, 540), open, locked)) {
        if (page == 0) {
            rvn::PageTitle("General", "Changes apply instantly and are saved to your profile.");

            const char* modes[] = { "Simple", "Advanced" };
            rvn::Tabs("mode", modes, 2, &S.mode);
            rvn::Spacer();

            rvn::Columns(2);
            rvn::BeginCard("##main", "Overlay");
            rvn::Checkbox("Enabled", &S.enabled);
            rvn::Checkbox("Show FPS", &S.showFps);
            rvn::Checkbox("Hide from screen capture", &S.streamProof);
            rvn::SliderFloat("UI scale", &S.scale, 0.75f, 1.5f, "%.2fx");
            rvn::EndCard();
            rvn::NextColumn();
            rvn::BeginCard("##look", "Look");
            const char* themes[] = { "Revenant", "Revenant dark", "True black", "Neon purple" };
            if (rvn::Combo("Theme", &S.theme, themes, 4)) {
                const rvn::Theme all[] = { rvn::Revenant(), rvn::RevenantDark(), rvn::TasteDark(), rvn::ProMax() };
                rvn::SetTheme(all[S.theme]);
            }
            rvn::ColorEdit("Accent colour", S.color);
            rvn::SliderFloat("Opacity", &S.opacity, 0.2f, 1.0f, "%.2f");
            rvn::EndCard();
            rvn::EndColumns();

            rvn::BeginCard("##perf", "Performance");
            rvn::SliderInt("FPS cap", &S.fpsCap, 30, 240);
            rvn::Checkbox("Sounds", &S.sounds);
            rvn::Spacer(4);
            if (rvn::Button("Save profile")) { /* save */ }
            ImGui::SameLine();
            if (rvn::GhostButton("Reset to defaults")) S = Settings();
            rvn::EndCard();
        }
        else if (page == 1) {
            if (locked[1]) {
                // Set only what you want to change; everything left out uses the default wording.
                static const char* perks[] = { "Visuals with live preview", "Custom colours for every overlay", "Priority support on Discord" };
                rvn::LockedPageText L;
                L.page = "Visuals";
                L.requiredPlan = "Normal";
                L.currentPlan = "Lite";
                L.perks = perks;
                L.perkCount = 3;
                // L.title   = "Unlock Visuals";          // your own heading
                // L.message = "...";                     // your own sentence
                // L.requiredTag = "";                    // "" hides a line
                if (rvn::LockedPage(L)) { /* open your upgrade link or store page */ }
            }
            else DrawVisualsPage();
        }
        else if (page == 3) {
            rvn::PageTitle("Account");
            rvn::BeginCard("##acc");
            rvn::Stat("Key time left", "20h 59m", "1-day key");
            ImGui::SameLine(0, 48);
            rvn::Stat("HWID resets", "1 of 2");
            rvn::Spacer(6);
            const char* plans[] = { "Lite", "Normal" };
            int p = (int)plan;
            if (rvn::Tabs("plan", plans, 2, &p)) plan = (Plan)p;   // demo only: lets you flip plans to test locked pages
            rvn::Spacer(6);
            rvn::Progress(0.87f);
            rvn::Spacer(6);
            rvn::Pill("Running", rvn::PillKind::Ok);
            ImGui::SameLine();
            rvn::Pill("Update pending", rvn::PillKind::Warn);
            rvn::Spacer(6);
            rvn::InputText("Display name", S.name, sizeof S.name, "Your name");
            rvn::DangerButton("Sign out");
            rvn::EndCard();
        }
        else {
            rvn::PageTitle(pages[page], "Nothing here yet.");
        }
    }
    rvn::EndApp();

    // On the Visuals page, a separate preview window sits beside the menu.
    if (page == 1 && !locked[1]) {
        if (rvn::BeginWindow("ESP preview", ImVec2(300, 0))) {
            DrawEspPreview(256.0f, 400.0f);
            rvn::Spacer(4);
            rvn::TextMuted("Sample target: %s, %d HP, %d m.", P.name, P.health, P.distance);
        }
        rvn::EndWindow();
        return;
    }

    // A small standalone window built from the same pieces.
    static bool info = true;
    if (info) {
        if (rvn::BeginWindow("Status", ImVec2(300, 0), &info)) {
            rvn::Stat("FPS", "143", "Capped at 144");
            rvn::Spacer(8);
            rvn::Checkbox("Pin to corner", &S.enabled);
        }
        rvn::EndWindow();
    }
}
