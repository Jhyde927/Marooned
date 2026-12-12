#pragma once
#include "raylib.h"
#include <cstddef>
#include "level.h"
#include "camera_system.h"

namespace MainMenu
{

    extern std::vector<PreviewInfo> gLevelPreviews;

    struct State
    {
        int selectedOption = 0;   // persistent focus (keyboard/gamepad)
        int hoveredOption  = -1;  // transient mouse hover
        bool usingMouse    = false;

        bool showControls = false;
        bool showPreview = false;
        bool showOptions = false;
        bool showMenu = true;
        bool modsSelected = false;
        const PreviewInfo* currentPreview = nullptr;
        float pressFlash[4] = { 0,0,0,0 }; // seconds remaining for “push” effect

        bool sensitivitySliderDragging = false;
        bool drawDistanceSliderDragging = false;
        bool FOVSliderDragging = false;
    };

    enum class Action
    {
        None,
        StartGame,
        Resume,
        CycleLevel,
        Options,
        ToggleFullscreen,
        Quit,
        Back
    };


    struct Layout
    {
        Rectangle selectable[6]; // Start, Level, Controls, Fullscreen, Quit, 
    };

    struct ControlsPanel
    {
        Rectangle rect;
        float padding = 18.0f;
    };




    // Call once if you want to reset selection when entering menu
    inline void Reset(State& s) { s.selectedOption = 0; }
    void SetCurrentPreview(int levelIndex);
    Layout ComputeOptionsLayout(float menuX, float baseY, float gapY, float btnW, float btnH);
    Layout ComputeLayout(float menuX,
                         float baseY,
                         float gapY,
                         float btnW,
                         float btnH);

    Action Update(State& s, float dt,
                  int optionsCount,
                  int& levelIndex,
                  int levelsCount,
                  const Layout& layout);
    



    // Draws your title + menu lines (same look, shadowed text).
    void Draw(const State& s,
              int levelIndex,
              const LevelData* levels,
              int levelsCount);


        
    void InitLevelPreviewFromSavedLevel();
}
