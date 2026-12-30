#include "main_menu.h"
#include <algorithm>
#include <cmath>
#include <string>
#include "world.h"
#include "fullscreen_toggle.h"
#include "raylib.h"
#include "rlgl.h"
#include "game_settings.h"
#include "saveGame.h"
#include <cstring>

void CycleDiscoveredLevel(int& levelIndex, int direction, int levelsCount)
{
    if (levelsCount <= 0) return;

    // All custom levels are immediately available.
    if (GameSettings::useMods)
    {
        levelIndex += direction;

        if (levelIndex < 0)
            levelIndex = levelsCount - 1;
        else if (levelIndex >= levelsCount)
            levelIndex = 0;

        return;
    }

    // Existing campaign logic continues here.
    std::vector<int> availableLevels;

    for (int index : save.discoveredLevels)
    {
        if (index >= 0 && index < levelsCount)
        {
            availableLevels.push_back(index);
        }
    }

    // A new or damaged save should at least allow Middle Island.
    if (availableLevels.empty())
    {
        availableLevels.push_back(0);
    }

    constexpr int shopLevelIndex = 18;

    const auto shop = std::find(
        availableLevels.begin(), availableLevels.end(), shopLevelIndex);

    if (shop != availableLevels.end())
    {
        std::rotate(shop, shop + 1, availableLevels.end()); //Force Shop to the end of the list. 
    }

    auto it = std::find(
        availableLevels.begin(),
        availableLevels.end(),
        levelIndex);

    int selection = 0;

    if (it != availableLevels.end())
    {
        selection = static_cast<int>(
            std::distance(availableLevels.begin(), it));
    }

    selection += direction;

    if (selection < 0)
    {
        selection = static_cast<int>(availableLevels.size()) - 1;
    }
    else if (selection >= static_cast<int>(availableLevels.size()))
    {
        selection = 0;
    }

    // Convert the menu position back into the real levels[] index.
    levelIndex = availableLevels[selection];
}

static float optionsInputLockTimer = 0.0f;

static float Normalize01(float value, float minValue, float maxValue)
{
    return (value - minValue) / (maxValue - minValue);
}

static float Denormalize01(float t, float minValue, float maxValue)
{
    return minValue + t * (maxValue - minValue);
}

static Rectangle GetSliderTrack(Rectangle r)
{
    return Rectangle{
        r.x + 18.0f,
        r.y + r.height * 0.5f - 5.0f,
        r.width - 36.0f - 55.0f,
        10.0f
    };
}

// static Rectangle GetSliderTrack(Rectangle r)
// {
//     return Rectangle{
//         r.x + 18.0f,
//         r.y + r.height * 0.5f - 5.0f,
//         r.width - 36.0f,
//         10.0f
//     };
// }

static void HandleSliderMouse(Rectangle r, float& value, float minValue, float maxValue, bool &dragging, int &dragCount)
{
    Vector2 m = GetMousePosition();
    Rectangle track = GetSliderTrack(r);

    // Optional: make the clickable area taller than the visual track.
    Rectangle hitbox = {
        track.x,
        track.y - 12.0f,
        track.width,
        track.height + 24.0f
    };

    bool mouseOn = CheckCollisionPointRec(m, hitbox);

    // we count drag count to avoid being able to drag multiple sliders at once
    if (mouseOn && dragCount == 0 && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        dragging = true;
        dragCount += 1;
    }

    if (dragging && !IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        dragging = false;
        dragCount -= 1;
    }

    if (dragging) {
        //float mouseX = Clamp(m.x, track.x, track.x + track.width);
        float t = (m.x - track.x) / track.width;
        t = Clamp(t, 0.0f, 1.0f);

        value = Denormalize01(t, minValue, maxValue);
    }
}



static inline void DrawControlsText(Font font, Rectangle r)
{
    const char* txt =
        "CONTROLS:\n"
        "\n"
        "WASD: Move\n"
        "Mouse: Look\n"
        "LMB: Fire\n"
        "RMB: Alt Fire\n"
        "Space: Jump\n"
        "Shift: Sprint\n"
        "E: Interact\n"
        "1-4: Weapons\n"
        "Enter: Use Powerup\n"
        "T: Switch Spell\n"
        
        "Esc: Back / Menu\n";

    float fontSize = 32.0f;
    float spacing  = 1.0f;

    float pad = 22.0f;
    Vector2 pos = { r.x + pad, r.y + pad };

    // Simple readability shadow
    Color shadow = {0,0,0,180};
    Color col    = BLACK;

    DrawTextEx(font, txt, {pos.x+1, pos.y+1}, fontSize, spacing, shadow);
    DrawTextEx(font, txt, pos,               fontSize, spacing, col);
}

static const PreviewInfo* GetPreviewForSelectionIndex(int selectionIndex)
{
    if (selectionIndex < 0 || selectionIndex >= (int)MainMenu::gLevelPreviews.size())
        return nullptr;

    const PreviewInfo& p = MainMenu::gLevelPreviews[selectionIndex];
    return p.IsValid() ? &p : nullptr;
}



// static Rectangle ComputePreviewPanelRect(const Rectangle& rStart, const Rectangle& rQuit)
// {
//     float panelX = rStart.x + rStart.width + 30.0f;
//     float panelY = rStart.y;
//     float panelW = 420.0f;
//     float panelH = (rQuit.y + rQuit.height) - rStart.y;

//     Rectangle r = { panelX, panelY, panelW, panelH };

//     // Keep it on-screen (important for small windows)
//     float rightEdge = r.x + r.width;
//     float maxRight  = (float)GetScreenWidth() - 20.0f;
//     if (rightEdge > maxRight) r.x -= (rightEdge - maxRight);

//     return r;
// }

Rectangle ComputePreviewPanelRect(Rectangle rTopButton)
{
    float gap = 24.0f;

    float x = rTopButton.x + rTopButton.width + gap;
    float y = rTopButton.y;

    float w = 300.0f;

    // Square preview area plus header and padding
    float previewSize = w - 36.0f;
    float h = previewSize + 90.0f;

    Rectangle r = { x, y, w, h };

    // Clamp to screen
    float right = r.x + r.width;
    float maxRight = (float)GetScreenWidth() - 20.0f;

    if (right > maxRight)
        r.x -= (right - maxRight);

    return r;
}




Rectangle ComputeControlsPanelRect(Rectangle rTopButton, Rectangle rBottomButton)
{
    float gap = 24.0f;

    float x = rTopButton.x + rTopButton.width + gap;
    float y = rTopButton.y;

    float h = (rBottomButton.y + rBottomButton.height) - rTopButton.y + 120.0f;
    float w = 300.0f; // pick a fixed width or compute from screen

    Rectangle r = { x, y, w, h };

    // Clamp to screen (important)
    float right = r.x + r.width;
    float maxRight = (float)GetScreenWidth() - 20.0f;
    if (right > maxRight) r.x -= (right - maxRight);

    return r;
}

Rectangle ComputeOptionsPanelRect(Rectangle rTopButton, Rectangle rBottomButton)
{
    //float gap = 24.0f;

    float x = GetScreenWidth()/2 - 185.0f;//rTopButton.x - rTopButton.width/2 + gap;
    float y = rTopButton.y;

    float h = (rBottomButton.y + rBottomButton.height) - rTopButton.y + 120.0f;
    float w = 370.0f; //centered on screen middle.  

    Rectangle r = { x, y, w, h };

    // Clamp to screen (important)
    float right = r.x + r.width;
    float maxRight = (float)GetScreenWidth() - 20.0f;
    if (right > maxRight)
        r.x -= (right - maxRight);

    return r;
}






static inline Color WithAlpha(Color c, float alphaMul)
{
    c.a = (unsigned char)(c.a * alphaMul);
    return c;
}

static inline Rectangle MakeButtonRect(float cx, float cy, float w, float h)
{
    return Rectangle{ cx - w*0.5f, cy - h*0.5f, w, h };
}


MainMenu::Layout MainMenu::ComputeLayout(float menuX, float baseY, float gapY, float btnW, float btnH)
{
    float cx = menuX + btnW * 0.5f;

    Layout L{};
    L.selectable[0] = MakeButtonRect(cx, baseY + gapY*0.0f, btnW, btnH); // Start
    L.selectable[1] = MakeButtonRect(cx, baseY + gapY*1.0f, btnW, btnH); // Level
    L.selectable[2] = MakeButtonRect(cx, baseY + gapY*2.0f, btnW, btnH); //Controls
    L.selectable[3] = MakeButtonRect(cx, baseY + gapY*3.0f, btnW, btnH); // Fullscreen
    L.selectable[4] = MakeButtonRect(cx, baseY + gapY*4.0f, btnW, btnH); // Quit

   

    return L;
}

MainMenu::Layout MainMenu::ComputeOptionsLayout(
    float menuX, float baseY, float gapY, float btnW, float btnH)
{
    (void)gapY;
    (void)btnH;

    float cx = menuX + btnW * 0.5f;

    Layout L{};

    float sliderW = btnW;
    float sliderH = 44.0f;
    float buttonH = 50.0f;

    // Sliders
    L.selectable[0] = MakeButtonRect(cx, baseY + 20.0f, sliderW, sliderH);
    L.selectable[1] = MakeButtonRect(cx, baseY + 90.0f, sliderW, sliderH);
    L.selectable[2] = MakeButtonRect(cx, baseY + 160.0f, sliderW, sliderH);

    // Checkboxes
    L.selectable[3] = MakeButtonRect(cx, baseY + 210.0f, btnW, 44.0f); // VSync
    L.selectable[4] = MakeButtonRect(cx, baseY + 254.0f, btnW, 44.0f); // DDA
    L.selectable[5] = MakeButtonRect(cx, baseY + 298.0f, btnW, 44.0f); // Bloom

    // Buttons
    L.selectable[6] = MakeButtonRect(cx, baseY + 352.0f, btnW, buttonH); // Delete Save
    L.selectable[7] = MakeButtonRect(cx, baseY + 410.0f, btnW, buttonH); // Back

    return L;
}

static inline void DrawMenuButtonRounded(Rectangle r, bool selected, float alphaMul = 1.0f, bool title = false)
{
    // Orangish-beige base palette (tweak)
    Color base      = WithAlpha({214, 182, 132, 255}, alphaMul);   
    Color baseHot   = WithAlpha({242, 212, 164, 240}, alphaMul);
    Color border    = WithAlpha({120,  86,  52, 220}, alphaMul);
    Color borderSel = WithAlpha({210, 170,  80, 235}, alphaMul);
    Color topHi     = WithAlpha({255, 255, 255,  35}, alphaMul);
    Color innerDark = WithAlpha({  0,   0,   0,  55}, alphaMul);

    float roundness = 0.25f;
    int   segments  = 12;

    Color face = WithAlpha({214, 182, 132, 0}, alphaMul); // lighter, warmer

    // --- Raised face panel ---
    float faceInset = 4.0f; // thickness of the outer rim


    if (title)
    {
        base = WithAlpha( { 200,  150,  100, 240 }, 0.9f);
        face = WithAlpha({ 214, 182, 132, 255 }, 1.0); // brighter cap
        faceInset = 8.0f;
        roundness = .125f;                                 // heavier slab
    }

    Rectangle faceRect = {
        r.x + faceInset,
        r.y + faceInset,
        r.width  - faceInset * 2.0f,
        r.height - faceInset * 2.0f
    };


    // Slightly smaller roundness so corners feel tighter
    float faceRoundness = roundness * 0.8f;
    DrawRectangleRounded(r, roundness, segments, selected ? baseHot : base);

    // Draw face
    DrawRectangleRounded(faceRect, faceRoundness, segments, face);

    // Optional: subtle edge on face to separate planes
    DrawRectangleRoundedLines(
        faceRect,
        faceRoundness,
        segments,
        WithAlpha({255,255,255,40}, alphaMul)
    );

    DrawRectangleRoundedLines(r, roundness, segments, selected ? borderSel : border);

    // Thicker inner groove (multiple inset lines)
    for (int i = 0; i < 5; ++i)
    {
        float inset = 0.0f + i;
        Rectangle inner = {
            r.x + inset,
            r.y + inset,
            r.width  - inset * 2.0f,
            r.height - inset * 2.0f
        };

        DrawRectangleRoundedLines(inner, roundness, segments, innerDark);
    }

    // Drop shadow (1–2 px below)
    Rectangle shadow = {
        r.x + 2,
        r.y + r.height - 1,
        r.width - 4,
        3
    };

    DrawRectangleRounded(shadow, 0.3f, 8, WithAlpha({0,0,0,35}, alphaMul));

    // Top highlight strip
    Rectangle hi = { r.x + 6, r.y + 5, r.width - 12, 6 };
    DrawRectangleRounded(hi, 0.9f, 8, topHi);
}

static inline void DrawVerticalFade(Rectangle r, Color bottom, Color top)
{
    DrawRectangleGradientV(
        (int)r.x, (int)r.y,
        (int)r.width, (int)r.height,
        top, bottom
    );
}


static inline Rectangle InsetRect(Rectangle r, float inset)
{
    return { r.x + inset, r.y + inset, r.width - inset*2.0f, r.height - inset*2.0f };
}

static inline void DrawStoneSlab(Rectangle r, bool selected, float alphaMul = 1.0f)
{
    // Cool gray stone palette
    Color base      = WithAlpha({ 240, 240, 240, 0 }, alphaMul);
    Color baseHot   = WithAlpha({ 255, 255, 255, 0 }, alphaMul); // selected slightly brighter
    Color border    = WithAlpha({  45,  50,  58, 0 }, alphaMul);
    Color bevelHi   = WithAlpha({ 255, 255, 255,  0 }, alphaMul); // top-left rim
    Color bevelLo   = WithAlpha({   0,   0,   0,  0 }, alphaMul); // bottom-right rim
    Color face      = WithAlpha({ 0, 0, 0, 0}, alphaMul); // inner face
    Color faceEdge  = WithAlpha({ 255, 255, 255,  0 }, alphaMul);

    float roundness = 0.1f;
    int   segments  = 12;

    // Slab fill
    DrawRectangleRounded(r, roundness, segments, selected ? baseHot : base);

    // Outer dark edge
    DrawRectangleRoundedLines(r, roundness, segments, border);

    // Bevel rim: draw multiple inset outlines (gives "cut stone" thickness)
    // We fake lighting: highlight near top-left, shadow near bottom-right
    for (int i = 0; i < 7; ++i)
    {
        float inset = (float)i;
        Rectangle ri = InsetRect(r, inset);

        // Top-left highlight
        DrawRectangleRoundedLines(ri, roundness, segments, bevelHi);

        // Bottom-right shadow (same stroke, but stronger as it goes inward)
        Color lo = bevelLo;
        lo.a = (unsigned char)std::min(255, (int)lo.a + i*4);
        DrawRectangleRoundedLines(ri, roundness, segments, lo);
    }

    // Inner face (slightly inset, slightly tighter corners)
    float faceInset = 8.0f;
    Rectangle rf = InsetRect(r, faceInset);
    float faceRound = roundness * 0.85f;
    DrawRectangleRounded(rf, faceRound, segments, face);
    DrawRectangleRoundedLines(rf, faceRound, segments, faceEdge);

}

static inline void DrawStoneOutlinedText(Font font, const char* text,
                                         Rectangle r, float fontSize, float spacing)
{
    // Dark stone shadow / outline
    Color outline = { 25, 28, 34, 255 };   // deep slate
    Color fill    = { 176,  32,  38, 255 }; // light stone highlight

    Vector2 sz = MeasureTextEx(font, text, fontSize, spacing);
    Vector2 p  = {
        r.x + (r.width  - sz.x) * 0.5f,
        r.y + (r.height - sz.y) * 0.5f
    };

    // Outline thickness
    const int t = 3;

    // Draw outline (8-direction)
    for (int y = -t; y <= t; ++y)
    {
        for (int x = -t; x <= t; ++x)
        {
            if (x == 0 && y == 0) continue;
            DrawTextEx(font, text,
                       { p.x + (float)x, p.y + (float)y },
                       fontSize, spacing, outline);
        }
    }

    // Main fill
    DrawTextEx(font, text, p, fontSize, spacing, fill);
}


static inline void DrawControlsPanelAsButton(Rectangle r)
{
    // Reuse your existing button renderer as the panel background
    // selected=false so it uses the normal palette
    DrawMenuButtonRounded(r, false, 1.0f, true);
}

static inline void DrawOptionsPanelAsButton(Rectangle r)
{
    // Reuse your existing button renderer as the panel background
    // selected=false so it uses the normal palette
    DrawMenuButtonRounded(r, false, 1.0f, true);
}


static inline void DrawCarvedText(Font font, const char* text, Rectangle r, float fontSize, float spacing, bool title = false, bool selected = false, Color overrideColor = BLANK)
{
    // dark “burnt” letter color
    Color ink = { 100, 70, 40, 255 };
    Color inkSelected = { 120, 90, 60, 255 };

    if (title) ink = {60, 40, 20, 255};

    if (overrideColor.a > 0)
    {
        ink = overrideColor;
        inkSelected = overrideColor;
    }

    // subtle top-left highlight (makes it look carved)
    Color hi  = { 255, 255, 255, 85 };

    Vector2 sz = MeasureTextEx(font, text, fontSize, spacing);
    Vector2 p  = { r.x + (r.width - sz.x)*0.5f,
                   r.y + (r.height - sz.y)*0.5f };

    // Highlight first (top-left)
    DrawTextEx(font, text, { p.x - 1, p.y - 1 }, fontSize, spacing, hi);

    // Main “engraved” text (slightly down-right)
    DrawTextEx(font, text, { p.x + 1, p.y + 1 }, fontSize, spacing, (selected ? inkSelected : ink));

    // Optional: reinforce center
    DrawTextEx(font, text, p, fontSize, spacing, (selected ? inkSelected : ink));
}



static inline void DrawCenteredShadowedText(Font font, const char* text,
                                            Rectangle r, float fontSize, float spacing,
                                            Color col, int shadowPx, Color shadowCol)
{
    Vector2 sz = MeasureTextEx(font, text, fontSize, spacing);
    Vector2 pos = {
        r.x + (r.width  - sz.x) * 0.5f,
        r.y + (r.height - sz.y) * 0.5f
    };
    DrawTextEx(font, text, {pos.x + (float)shadowPx, pos.y + (float)shadowPx}, fontSize, spacing, shadowCol);
    DrawTextEx(font, text, pos, fontSize, spacing, col);
}


static inline Rectangle PadRect(Rectangle r, float px, float py)
{
    r.x -= px; r.y -= py;
    r.width  += px*2.0f;
    r.height += py*2.0f;
    return r;
}


static void DrawLevelPreviewPanel(const Rectangle& panelRect, const PreviewInfo* preview)
{
    // Background uses your existing menu/button style
    DrawControlsPanelAsButton(panelRect);

    auto& font = R.GetFont("Pieces");

    // Title
    const char* header = "Map Preview";
    float headerSize = 44.0f;
    float headerSpacing = 2.0f;

    Rectangle rHeader = panelRect;
    rHeader.height = 60.0f;
    DrawCarvedText(font, header, rHeader, headerSize, headerSpacing, false, false);

    // Inner content area (padding)
    Rectangle inner = panelRect;
    inner.x += 18.0f;
    inner.y += 72.0f;
    inner.width  -= 36.0f;
    inner.height -= 90.0f;

    if (!preview)
    {
        DrawTextEx(GetFontDefault(), "No preview available", { inner.x, inner.y }, 20.0f, 1.0f, RAYWHITE);
        return;
    }

    Texture2D& tex = R.GetTexture(preview->textureKey);

    // Preserve aspect ratio, fit inside 'inner'
    float sx = inner.width  / (float)tex.width;
    float sy = inner.height / (float)tex.height;

    float s = (sx < sy) ? sx : sy;

    float drawW = tex.width  * s;
    float drawH = tex.height * s;

    float dx = inner.x + (inner.width  - drawW) * 0.5f;
    //float dy = inner.y + (inner.height - drawH) * 0.125f; //quarter of the way down. 
    float dy = inner.y + (inner.height - drawH) * 0.5f;

    Rectangle src = { 0, 0, (float)tex.width, (float)tex.height };
    Rectangle dst = { dx, dy, drawW, drawH };

    DrawTexturePro(tex, src, dst, {0,0}, 0.0f, WHITE);

}




static inline void DrawTextExShadowed(Font font,
                                      const char* text,
                                      Vector2 pos,
                                      float fontSize,
                                      float spacing,
                                      Color color,
                                      int shadowPx = -1,
                                      Color shadowCol = {0,0,0,190})
{
    if (shadowPx < 0) shadowPx = std::max(1, (int)std::round(fontSize/18.0f));
    Vector2 sh = { (float)shadowPx, (float)shadowPx };
    DrawTextEx(font, text, {pos.x + sh.x, pos.y + sh.y}, fontSize, spacing, shadowCol);
    DrawTextEx(font, text, pos,                           fontSize, spacing, color);
}

static inline void DrawTextExShadowed(Font font,
                                      const std::string& s,
                                      Vector2 pos,
                                      float fontSize,
                                      float spacing,
                                      Color color,
                                      int shadowPx = -1,
                                      Color shadowCol = {0,0,0,190})
{
    DrawTextExShadowed(font, s.c_str(), pos, fontSize, spacing, color, shadowPx, shadowCol);
}



static int WrapIndex(int i, int count)
{
    if (count <= 0) return 0;
    i %= count;
    if (i < 0) i += count;
    return i;
}

// Returns -1, 0, +1 for menu navigation using a stick with repeat.
static int StickNavStep(float stickY, float dt)
{
    // stickY: up = -1, down = +1 (raylib)
    const float DEADZONE = 0.35f;
    const float FIRST_DELAY = 0.25f; // delay before repeating when held
    const float REPEAT_RATE = 0.10f; // repeat interval

    static float holdTimer = 0.0f;
    static float repeatTimer = 0.0f;
    static int lastDir = 0;

    int dir = 0;
    if (stickY < -DEADZONE) dir = -1; // UP
    else if (stickY > DEADZONE) dir = +1; // DOWN

    if (dir == 0)
    {
        holdTimer = 0.0f;
        repeatTimer = 0.0f;
        lastDir = 0;
        return 0;
    }

    // New direction or fresh push -> instant step
    if (dir != lastDir)
    {
        lastDir = dir;
        holdTimer = 0.0f;
        repeatTimer = 0.0f;
        return dir;
    }

    // Held: wait first delay then repeat
    holdTimer += dt;
    if (holdTimer < FIRST_DELAY) return 0;

    repeatTimer += dt;
    if (repeatTimer >= REPEAT_RATE)
    {
        repeatTimer = 0.0f;
        return dir;
    }

    return 0;
}

static inline void ApplyVSyncSetting()
{
    if (GameSettings::useVsync)
    {
        SetWindowState(FLAG_VSYNC_HINT);
    }
    else
    {
        ClearWindowState(FLAG_VSYNC_HINT);
    }
}

static Rectangle GetModsCheckboxRect()
{
    return {
        GetScreenWidth() - 250.0f,
        30.0f,
        220.0f,
        50.0f
    };
}

static void DrawCheckbox(Font font,
                         Rectangle r,
                         const char* label,
                         bool checked,
                         bool selected,
                         Color textColor = BLANK,
                         bool showBacking = true)
{
    // Label area on the left, square on the right
    float boxSize = 30.0f;

    Rectangle labelRect = {
        r.x,
        r.y,
        r.width - boxSize - 18.0f,
        r.height
    };

    Rectangle box = {
        r.x + r.width - boxSize - 8.0f,
        r.y + r.height * 0.5f - boxSize * 0.5f,
        boxSize,
        boxSize
    };

    // Optional subtle selected backing, so keyboard/controller focus is visible
    if (selected && showBacking)
    {
        Rectangle backing = {
            r.x - 8.0f,
            r.y - 5.0f,
            r.width + 16.0f,
            r.height + 10.0f
        };

        DrawRectangleRounded(backing, 0.25f, 12, {242, 212, 164, 80});
        DrawRectangleRoundedLines(backing, 0.25f, 12, {120, 86, 52, 180});
    }

    // Text
    DrawCarvedText(font, label, labelRect, 34.0f, 1.0f, false, selected, textColor);

    Color boxColor = (textColor.a > 0)
    ? textColor
    : Color{80, 55, 35, 255};

    if (checked)
    {
        // VSync ON: solid filled brown square, no border
        DrawRectangleRec(box, boxColor);
    }
    else
    {
        // VSync OFF: empty square outline only
        DrawRectangleLinesEx(box, 2.0f, boxColor);
    }
}

static void DrawSlider(Font font, Rectangle r, const char* label,
                       float value, float minValue, float maxValue,
                       bool selected, bool showValue = true)
{
    // Label centered above slider
    Rectangle labelRect = {
        r.x,
        r.y - 28.0f,
        r.width,
        34.0f
    };

    DrawCarvedText(font, label, labelRect, 34.0f, 1.0f, false, selected);

    // Track
    Rectangle track = GetSliderTrack(r);

    DrawRectangleRounded(track, 0.5f, 12, {80, 55, 35, 220});

    float t = Normalize01(value, minValue, maxValue);
    t = Clamp(t, 0.0f, 1.0f);

    float knobX = track.x + track.width * t;

    Rectangle knob = {
        knobX - 12.0f,
        track.y - 10.0f,
        24.0f,
        30.0f
    };

    DrawRectangleRounded(knob, 0.35f, 12,
        selected ? Color{242, 212, 164, 255}
                 : Color{214, 182, 132, 255});

    DrawRectangleRoundedLines(
        knob, 0.35f, 12, {100, 70, 40, 255}
    );

    // Numerical value to the right of slider
    if (showValue)
    {
        Rectangle valueRect = {
            track.x + track.width + 16.0f,
            r.y,
            55.0f,
            r.height
        };

        char valueText[32];

        if (std::strcmp(label, "FOV") == 0)
            snprintf(valueText, sizeof(valueText), "%.0f", value);
        else if (std::strcmp(label, "Draw Distance") == 0)
            snprintf(valueText, sizeof(valueText), "%.0fk", value / 1000.0f);
        else
            snprintf(valueText, sizeof(valueText), "%.3f", value);

        DrawCarvedText(font, valueText, valueRect,
                    20.0f, 1.0f, false, selected);
    }
}

// static void DrawSlider(Font font, Rectangle r, const char* label, float value, float minValue, float maxValue, bool selected, bool showValue = true)
// {
//     // Label centered above
//     Rectangle labelRect = {
//         r.x,
//         r.y - 58.0f,
//         r.width,
//         34.0f
//     };

//     DrawCarvedText(font, label, labelRect, 34.0f, 1.0f, false, selected);

//     // Value centered below label / above slider
//     if (showValue)
//     {
//         Rectangle valueRect = {
//             r.x,
//             r.y - 28.0f,
//             r.width,
//             26.0f
//         };

//         char valueText[32];
//         snprintf(valueText, sizeof(valueText), "%.3f", value);

//         //snprintf(valueText, sizeof(valueText), "%.0fk", value / 1000.0f);

//         DrawCarvedText(font, valueText, valueRect, 24.0f, 1.0f, false, selected);
//     }

//     // Track
//     Rectangle track = GetSliderTrack(r);

//     DrawRectangleRounded(track, 0.5f, 12, {80, 55, 35, 220});

//     float t = Normalize01(value, minValue, maxValue);
//     t = Clamp(t, 0.0f, 1.0f);

//     float knobX = track.x + track.width * t;

//     Rectangle knob = {
//         knobX - 12.0f,
//         track.y - 10.0f,
//         24.0f,
//         30.0f
//     };

//     DrawRectangleRounded(knob, 0.35f, 12, selected ? Color{242, 212, 164, 255}
//                                                    : Color{214, 182, 132, 255});

//     DrawRectangleRoundedLines(knob, 0.35f, 12, {100, 70, 40, 255});
// }

// -------- API --------

namespace MainMenu
{

    std::vector<PreviewInfo> gLevelPreviews;

    MainMenu::Action Update(State& s, float dt, int optionsCount, int& levelIndex, int levelsCount, const Layout& L)
    {

        if (optionsInputLockTimer > 0.0f)
        {
            optionsInputLockTimer -= GetFrameTime();
        }
        
        auto SplitLevelRow = [&](Rectangle rLevel, Rectangle& rMinus, Rectangle& rCenter, Rectangle& rPlus)
        {
            float sideW = rLevel.height; // square buttons

            rMinus  = { rLevel.x, rLevel.y, sideW, rLevel.height };
            rPlus   = { rLevel.x + rLevel.width - sideW, rLevel.y, sideW, rLevel.height };
            rCenter = { rLevel.x + sideW, rLevel.y, rLevel.width - sideW*2.0f, rLevel.height };
        };


        if (s.showOptions && IsKeyPressed(KEY_ESCAPE))
        {
            s.showPreview = false;
            s.showOptions = false;
            s.showMenu = true;
            return Action::None;
        }

        for (int i = 0; i < 4; ++i) //button press flash
        {
            if (s.pressFlash[i] > 0.0f)
            {
                s.pressFlash[i] -= dt;
                if (s.pressFlash[i] < 0.0f) s.pressFlash[i] = 0.0f;
            }
        }

        // --- Keyboard + Gamepad navigation ---
        int navStep = 0;

        // Keyboard (one-shot)
        if (IsKeyPressed(KEY_UP))   navStep -= 1;
        if (IsKeyPressed(KEY_DOWN)) navStep += 1;

        // Keyboard repeat (your style, but dt-based)
        static constexpr float KEY_DELAY = 0.50f;
        static float upKeyTimer = 0.0f;
        static float downKeyTimer = 0.0f;

        if (IsKeyDown(KEY_UP)) {
            upKeyTimer += dt;
            if (upKeyTimer >= KEY_DELAY) { upKeyTimer = 0.0f; navStep -= 1; }
        } else upKeyTimer = 0.0f;

        if (IsKeyDown(KEY_DOWN)) {
            downKeyTimer += dt;
            if (downKeyTimer >= KEY_DELAY) { downKeyTimer = 0.0f; navStep += 1; }
        } else downKeyTimer = 0.0f;

        // Gamepad: D-pad
        if (IsGamepadAvailable(0))
        {
            if (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_UP))   navStep -= 1;
            if (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_DOWN)) navStep += 1;

            // Gamepad: left stick with repeat
            float ly = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_Y); // up=-1, down=+1
            navStep += StickNavStep(ly, dt);
        }

        if (navStep != 0)
        {
            s.usingMouse = false; // last input is keyboard/gamepad
            s.selectedOption = WrapIndex(s.selectedOption + navStep, optionsCount);
        }

        auto TriggerPress = [&]()
        {
            int idx = s.selectedOption;
            if (idx >= 0 && idx < 4) s.pressFlash[idx] = 0.1f; // 100ms 
        };

        if (s.selectedOption != 6)
        {
            s.confirmDeleteSave = false;
        }

        auto ActivateSelected = [&]() -> Action
        {
            if (s.showOptions)
            {
                switch (s.selectedOption)
                {
                    case 0:
                        return Action::None; // mouse sensitivity slider

                    case 1:
                        return Action::None; // draw distance slider

                    case 2:
                        return Action::None; // FOV

                    case 3:
                        GameSettings::useVsync = !GameSettings::useVsync;
                        ApplyVSyncSetting();
                        return Action::None;

                    case 4:
                        GameSettings::useDDALighting = !GameSettings::useDDALighting;
                        return Action::None;

                    case 5:
                        GameSettings::useBloom = !GameSettings::useBloom;
                        return Action::None;

                    case 6:
                    {
                        //if (levelLoaded) return Action::None;

                        if (!s.confirmDeleteSave)
                        {
                            s.confirmDeleteSave = true;
                            return Action::None;
                        }

                        s.confirmDeleteSave = false;
                        return Action::DeleteSave;
                    }

                    case 7:
                        s.confirmDeleteSave = false;
                        return Action::Back;
                }

                return Action::None;
            }

            switch (s.selectedOption)
            {
                case 0:
                    if (playerInit && levelIndex == gCurrentLevelIndex) return Action::Resume;

                    return Action::StartGame;
                case 1:

                    //CycleDiscoveredLevel(levelIndex, 1, levelsCount);
                    gMenu.currentPreview = GetPreviewForSelectionIndex(levelIndex);
                    return Action::CycleLevel;
                case 2: 
                    s.showMenu = false;
                    s.showOptions = true;
                    s.confirmDeleteSave = false;
                    s.showPreview = false;
                    optionsInputLockTimer = 0.15f;
                    return Action::Options;
                case 3:
                    ToggleBorderlessFullscreenClean();
                    isFullscreen = !isFullscreen;
                    return Action::ToggleFullscreen;
                case 4: return Action::Quit;
            }
            return Action::None;
        };

        bool activatePressed =
            IsKeyPressed(KEY_ENTER) ||
            (IsGamepadAvailable(0) && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN)); // A

        if (activatePressed){
            TriggerPress();
            return ActivateSelected();
            
        }

        // --- Mouse hover support ---
        Vector2 m = GetMousePosition();

        //use mods check box
        if (s.showMenu && !levelLoaded &&
            gFadePhase == FadePhase::Idle &&
            CheckCollisionPointRec(m, GetModsCheckboxRect()) &&
            IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        {
            return Action::ToggleMods;
        }

        int hovered = -1;
        for (int i = 0; i < optionsCount; ++i)
        {
            if (CheckCollisionPointRec(m, L.selectable[i]))
            {
                hovered = i;
                break;
            }
        }

        s.hoveredOption = hovered;

        if (hovered != -1)
        {
            s.usingMouse = true;
            // Optional: you can *also* move focus when hovering,
            // but do NOT set -1 when not hovering.
            s.selectedOption = hovered;
        }

        if (hovered != -1 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && s.showOptions)
        {
            TriggerPress();
            return ActivateSelected();
        }

        if (hovered != -1 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && s.showMenu)
        {
            // Special handling for the Level row: split into (-) [center] (+)
            if (hovered == 1 && levelsCount > 0)
            {
                Rectangle rMinus, rCenter, rPlus;
                SplitLevelRow(L.selectable[1], rMinus, rCenter, rPlus);

                if (CheckCollisionPointRec(m, rMinus))
                {
                    // back
                    CycleDiscoveredLevel(levelIndex, -1, levelsCount);
                    if (!s.showPreview) s.showPreview = true;
                    gMenu.currentPreview = GetPreviewForSelectionIndex(levelIndex);
                    TriggerPress();
                    return Action::CycleLevel;
                }
                else if (CheckCollisionPointRec(m, rPlus))
                {
                    // forward
                    CycleDiscoveredLevel(levelIndex, 1, levelsCount);
                    if (!s.showPreview) s.showPreview = true;
                    gMenu.currentPreview = GetPreviewForSelectionIndex(levelIndex);
                    TriggerPress();
                    return Action::CycleLevel;
                }
                else if (CheckCollisionPointRec(m, rCenter))
                {
                    s.showPreview = !s.showPreview;
                    TriggerPress();
                    return Action::None;
                }
            }else{ //select option, other than level
                TriggerPress();
                return ActivateSelected();
            }



            
        }

        if (s.showOptions)
        {
            if (optionsInputLockTimer <= 0.0f){
                int dragCount = s.sensitivitySliderDragging + s.drawDistanceSliderDragging + s.FOVSliderDragging;

                // Mouse sensitivity slider
                HandleSliderMouse(
                    L.selectable[0],
                    GameSettings::mouseSensitivity,
                    GameSettings::minMouseSensitivity,
                    GameSettings::maxMouseSensitivity,
                    s.sensitivitySliderDragging,
                    dragCount
                );

                // Draw distance slider
                HandleSliderMouse(
                    L.selectable[1],
                    GameSettings::maxDrawDist,
                    GameSettings::minDrawDist,
                    GameSettings::maxDrawDistLimit,
                    s.drawDistanceSliderDragging,
                    dragCount
                );

                // FOV slider
                HandleSliderMouse(
                    L.selectable[2],
                    GameSettings::fovY,
                    GameSettings::minFovY,
                    GameSettings::maxFovY,
                    s.FOVSliderDragging,
                    dragCount
                );

            

                bool leftPressed =
                    IsKeyPressed(KEY_LEFT) ||
                    (IsGamepadAvailable(0) && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_LEFT));

                bool rightPressed =
                    IsKeyPressed(KEY_RIGHT) ||
                    (IsGamepadAvailable(0) && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_RIGHT));

                // Keyboard/gamepad left-right adjustment while slider row is selected
                if (s.selectedOption == 0)
                {
                    float step = 0.0025f;

                    if (leftPressed)
                    {
                        GameSettings::mouseSensitivity -= step;
                    }

                    if (rightPressed)
                    {
                        GameSettings::mouseSensitivity += step;
                    }

                    GameSettings::mouseSensitivity = Clamp(
                        GameSettings::mouseSensitivity,
                        GameSettings::minMouseSensitivity,
                        GameSettings::maxMouseSensitivity
                    );
                }
                if (s.selectedOption == 1)
                {
                    float step = 1000.0f;

                    if (leftPressed)
                    GameSettings::maxDrawDist -= step;

                    if (rightPressed)
                        GameSettings::maxDrawDist += step;

                    GameSettings::maxDrawDist = Clamp(
                        GameSettings::maxDrawDist,
                        GameSettings::minDrawDist,
                        GameSettings::maxDrawDistLimit
                    );
                }

                if (s.selectedOption == 2)
                {
                    float step = 1.0f;

                    if (leftPressed)
                        GameSettings::fovY -= step;

                    if (rightPressed)
                        GameSettings::fovY += step;

                    GameSettings::fovY = Clamp(
                        GameSettings::fovY,
                        GameSettings::minFovY,
                        GameSettings::maxFovY
                    );
                }

            }
        }

        return Action::None;
    }

    void InitLevelPreviewFromSavedLevel()
    {
        int savedIndex = LoadLastLevel();

        // Default menu state

        // No saved level / first level / invalid value
        if (savedIndex <= 0)
            return;

        // Make sure preview list exists before this function is called
        if (savedIndex >= (int)MainMenu::gLevelPreviews.size())
            return;

        const PreviewInfo* preview = GetPreviewForSelectionIndex(savedIndex);

        if (!preview)
            return;

        
        gMenu.showPreview = true;
        gMenu.currentPreview = preview;

    }

    void SetCurrentPreview(int levelIndex){
        const PreviewInfo* preview = GetPreviewForSelectionIndex(levelIndex);
        gMenu.currentPreview = preview;
    }



    void Draw(const State& s,
              int levelIndex,
              const LevelData* levels,
              int levelsCount)
    {
        
        auto& pieces = R.GetFont("Pieces");
        //Texture2D& backFade = R.GetTexture("backFade");

        const char* title = "Marooned";
        float titleFontSize = 200.0f;
        float titleSpacing  = 10.0f;

        Vector2 titleSize = MeasureTextEx(pieces, title, titleFontSize, titleSpacing);

        float padX = -0.0f;
        float padY = -0.0f;

        float titleCX = GetScreenWidth() * 0.5f;
        float titleY  = 75.0f;

        Rectangle rTitle = {
            titleCX - titleSize.x*0.5f - padX,
            titleY,
            titleSize.x + padX*2.0f,
            titleSize.y + padY*2.0f
        };

        

        // --- Floating outlined title ---
        DrawStoneOutlinedText(pieces, title, rTitle, titleFontSize, titleSpacing);

        static bool hideMenuUI = false;

        if (IsKeyPressed(KEY_F9))
            hideMenuUI = !hideMenuUI;

        if (hideMenuUI)
            return;

        const char* levelName = (levels && levelsCount > 0) ? levels[levelIndex].name.c_str() : "None";
        float subtitleFontSize = 80.0f;
        float subtitleSpacing = 4.0f;

        Vector2 subtitleSize = MeasureTextEx(pieces, levelName, subtitleFontSize, subtitleSpacing);

        float subtitleCX = GetScreenWidth() * 0.5f;
        float subtitleY = titleY + titleSize.y * 0.5f + subtitleSize.y * 0.5f + 35.0f;

        Rectangle rSubtitle = {
            subtitleCX - subtitleSize.x * 0.5f,
            subtitleY,
            subtitleSize.x,
            subtitleSize.y
        };

        DrawStoneOutlinedText(pieces, levelName, rSubtitle, subtitleFontSize, subtitleSpacing);

        // --- Menu items (buttons) ---
        float menuFontSizeF = 60.0f;
        float menuSpacing   = 1.0f;
        //int   menuShadowPx  = std::max(1, (int)(menuFontSizeF/18.0f));

        float baseY = 375.0f;
        float gapY  = 75.0f;                 // spacing between rows
        float btnH  = menuFontSizeF + 6.0f; // button height
        float btnW  = 320.0f;                // fixed width
        float menuX = GetScreenWidth() / 2.f;// rTitle.x + (rTitle.width - btnW) * 0.5f;

        // Row centers (now 5 rows because we added a display row)
        Rectangle rStart    = MakeButtonRect(menuX, baseY + gapY*0.0f, btnW, btnH);
        Rectangle rLevel    = MakeButtonRect(menuX, baseY + gapY*1.0f, btnW, btnH);
        Rectangle rControls = MakeButtonRect(menuX, baseY + gapY*2.0f, btnW, btnH);
        Rectangle rFull     = MakeButtonRect(menuX, baseY + gapY*3.0f, btnW, btnH);
        Rectangle rQuit     = MakeButtonRect(menuX, baseY + gapY*4.0f, btnW, btnH); 

        // Rectangle rMenu     = MakeButtonRect(menuX, baseY + gapY*5.0f, btnW, btnH);
        // (void)rMenu; 

        // Split Level row into (-) [center] (+)
        float sideW = rLevel.height; // square mini-buttons

        Rectangle rLevelMinus  = { rLevel.x, rLevel.y, sideW, rLevel.height };
        Rectangle rLevelPlus   = { rLevel.x + rLevel.width - sideW, rLevel.y, sideW, rLevel.height };
        Rectangle rLevelCenter = { rLevel.x + sideW, rLevel.y, rLevel.width - sideW*2.0f, rLevel.height };


        //Rectangle rPanel = ComputeControlsPanelRect(rStart, rQuit);

        // Button labels
        const char* lblStart = "Start";
        if (playerInit && levelIndex == gCurrentLevelIndex) lblStart = "Resume"; //only resume if the current level = selected level. 

        const char* lblLevel = "Level";
        const char* lblControls = "Options";
        const char* lblFull  = "Fullscreen";
        const char* lblQuit  = "Quit";
        //const char* lblMenu  = "Menu";

        
        bool selStart    = (s.selectedOption == 0);
        //bool selLevel    = (s.selectedOption == 1);
        bool selControls = (s.selectedOption == 2);
        bool selFull     = (s.selectedOption == 3);
        bool selQuit     = (s.selectedOption == 4);

        //bool selMenu     = (s.selectedOption == 0);

        
        Vector2 m = GetMousePosition();
        bool hovMinus  = CheckCollisionPointRec(m, rLevelMinus);
        bool hovPlus   = CheckCollisionPointRec(m, rLevelPlus);
        bool hovCenter = CheckCollisionPointRec(m, rLevelCenter);

        // If you want hover to highlight these even if your Update sets selectedOption to -1 sometimes:
        bool selLevelMinus  = hovMinus;
        bool selLevelPlus   = hovPlus;
        bool selLevelCenter = hovCenter || (s.selectedOption == 1); // center highlights if row selected

        

        // Example: blink highlight off for Level when pressed
        if (s.pressFlash[1] > 0.05f)
        {
            //selLevel = false;
            selLevelMinus = false;
            selLevelPlus = false;
            //selLevelCenter = false; //looks better without the center flashing. 

        }



        // Panel box to the right of the buttons
        float panelX = rStart.x + rStart.width + 30.0f;
        float panelY = rStart.y;
        float panelW = 420.0f;
        float panelH = (rQuit.y + rQuit.height) - rStart.y; // same height as stack

        ControlsPanel panel;
        panel.rect = { panelX, panelY, panelW, panelH };

        //Rectangle pPanel = ComputePreviewPanelRect(rStart, rQuit); //preview panel

        // Keep it on-screen (important for small windows)
        float rightEdge = panel.rect.x + panel.rect.width;
        float maxRight  = (float)GetScreenWidth() - 20.0f;
        if (rightEdge > maxRight) panel.rect.x -= (rightEdge - maxRight);

        if (s.showOptions)
        {
            Rectangle oPanel = ComputeOptionsPanelRect(rStart, rQuit);
            DrawOptionsPanelAsButton(oPanel);
            float optionButtonHeight = 50.0f;
            // Recreate the same options layout for drawing
            Layout optL = ComputeOptionsLayout(menuX - btnW * 0.5f, baseY, gapY, btnW, optionButtonHeight);

            Rectangle rSensitivity = optL.selectable[0];
            Rectangle rDrawDist    = optL.selectable[1];
            Rectangle rFov         = optL.selectable[2];
            Rectangle rVsync       = optL.selectable[3];
            Rectangle rDDA         = optL.selectable[4];
            Rectangle rBloom       = optL.selectable[5];
            Rectangle rDeleteSave  = optL.selectable[6];
            Rectangle rBack        = optL.selectable[7];

            bool selSensitivity = (s.selectedOption == 0);
            bool selDrawDist    = (s.selectedOption == 1);
            bool selFov         = (s.selectedOption == 2);
            bool selVsync       = (s.selectedOption == 3);
            bool selDDA         = (s.selectedOption == 4);
            bool selBloom       = (s.selectedOption == 5);
            bool selDeleteSave  = (s.selectedOption == 6);
            bool selBack        = (s.selectedOption == 7);

            DrawSlider(
                pieces,
                rSensitivity,
                "Look Sensitivity",
                GameSettings::mouseSensitivity,
                GameSettings::minMouseSensitivity,
                GameSettings::maxMouseSensitivity,
                selSensitivity
            );

            DrawSlider(
                pieces,
                rDrawDist,
                "Draw Distance",
                GameSettings::maxDrawDist,
                GameSettings::minDrawDist,
                GameSettings::maxDrawDistLimit,
                selDrawDist
            );

            DrawSlider(
                pieces,
                rFov,
                "FOV",
                GameSettings::fovY,
                GameSettings::minFovY,
                GameSettings::maxFovY,
                selFov,
                true
            );

            // VSync
            DrawCheckbox(
                pieces,
                rVsync,
                "Use VSync",
                GameSettings::useVsync,
                selVsync
            );

            // DDA Lighting
            DrawCheckbox(
                pieces,
                rDDA,
                "DDA Lighting",
                GameSettings::useDDALighting,
                selDDA
            );

            // Bloom
            DrawCheckbox(
                pieces,
                rBloom,
                "Use Bloom",
                GameSettings::useBloom,
                selBloom
            );

            // Delete Save
            const char* deleteText = s.confirmDeleteSave
                ? "Are You Sure?"
                : "Delete Save";

            DrawMenuButtonRounded(rDeleteSave, selDeleteSave);

            DrawCarvedText(
                pieces,
                deleteText,
                rDeleteSave,
                menuFontSizeF / 2,
                menuSpacing,
                false,
                selDeleteSave
            );

            // Back
            DrawMenuButtonRounded(rBack, selBack);

            DrawCarvedText(
                pieces,
                "Back",
                rBack,
                menuFontSizeF / 2,
                menuSpacing,
                false,
                selBack
            );

            // Optional controls panel on the side
            Rectangle rPanel = ComputeControlsPanelRect(rStart, rQuit);
            DrawControlsPanelAsButton(rPanel);
            DrawControlsText(R.GetFont("Pieces"), rPanel);
        }

        if (s.showPreview && s.currentPreview)
        {
            Rectangle rPreview = ComputePreviewPanelRect(rStart);
            DrawLevelPreviewPanel(rPreview, s.currentPreview);
        }

        if (s.showMenu){

            if (!levelLoaded)
            {
                Rectangle rMods = GetModsCheckboxRect();
                bool hovMods = CheckCollisionPointRec(m, rMods);

                DrawCheckbox(
                    pieces,
                    rMods,
                    "Use Mods",
                    GameSettings::useMods,
                    hovMods,
                    BLACK,
                    false
                );
            }

            // Draw selectable buttons (highlight only these)
            DrawMenuButtonRounded(rStart, selStart);

            // Draw center "Level" button + mini +/- buttons
            DrawMenuButtonRounded(rLevelCenter, selLevelCenter);
            DrawMenuButtonRounded(rLevelMinus,  selLevelMinus);
            DrawMenuButtonRounded(rLevelPlus,   selLevelPlus);
            
            DrawMenuButtonRounded(rControls, selControls);
            DrawMenuButtonRounded(rFull,  selFull);
            DrawMenuButtonRounded(rQuit,  selQuit);

            // Centered text

            DrawCarvedText(pieces, lblStart, rStart, menuFontSizeF, menuSpacing, false, selStart);
            //DrawCarvedText(pieces, lblLevel, rLevel, menuFontSizeF, menuSpacing, false, selLevel);
            DrawCarvedText(pieces, lblControls,  rControls,  menuFontSizeF, menuSpacing, false, selControls);
            DrawCarvedText(pieces, lblFull,  rFull,  menuFontSizeF, menuSpacing, false, selFull);
            DrawCarvedText(pieces, lblQuit,  rQuit,  menuFontSizeF, menuSpacing, false, selQuit);



            // Center label
            DrawCarvedText(pieces, lblLevel, rLevelCenter, menuFontSizeF, menuSpacing, false, selLevelCenter);

            // Mini labels (+ / -) — slightly bigger usually looks nice
            float pmFont = menuFontSizeF; // or menuFontSizeF * 1.1f
            DrawCarvedText(GetFontDefault(), "-", rLevelMinus, pmFont, menuSpacing, false, selLevelMinus);
            DrawCarvedText(GetFontDefault(), "+", rLevelPlus,  pmFont, menuSpacing, false, selLevelPlus);

        }
    }
}




