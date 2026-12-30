// ui.cpp
#include "ui.h"
#include <cmath>
#include "raymath.h"
#include "level.h"
#include "resourceManager.h"
#include "weapon.h"
#include "world.h"
#include "utilities.h"
#include "camera_system.h"
#include "render_pipeline.h"
#include "main_menu.h"
#include "JournalUI.h"
#include "sound_manager.h"
#include "algorithm"
#include "shaderSetup.h"
#include "saveGame.h"
#include "dungeonMods.h"
#include "debug_console.h"
#include "shopPortals.h"

WeaponBar gWeaponBar;
std::vector<SlashEffect> gSlashEffects;
float levelLoadProgress = 0.0f;

static HintManager hints;   // one global-ish instance, private to UI.cpp
DialogManager dialogManager;

bool gHermitIntroDone = false;     // set true after the dialog fully ends once
bool gHermitFollowing = false;

static int gActiveNpcIndex = -1;

void InitDialogs()
{
    dialogManager.SetHintManager(&hints);

    dialogManager.SetFont(
        R.GetFont("Kingthings"), // or whatever you use for hints
        24.0f,
        2.0f
    );

    dialogManager.AddDialog("shopkeeper_1", {"Welcome", "Have a look around", "See anything you like?"});

    dialogManager.AddDialog(
        "hermit_intro",
        {
        "Ahoy!",
        "Another poor soul washed ashore...",
        "Alas.",
        "I've been working on a raft to get off this rock",
        "I just need three more pieces", 
        "Onced you have found all three, return here and we can set sail."
        }

    );

    dialogManager.AddDialog(
        "hermit_harpoon",
        {
            "Ahh, there you are!",
            "I found this washed up on shore.",
            "Thought you might have some use for it.",
            "Attach it to your crossbow and press RMB to fire a harpoon."
        }
    );


    dialogManager.AddDialog(
        "hermit_2",
        {
            "You're still alive?",
            "We got to get out of here.",
            "I'll follow you."
        }
    );

    dialogManager.AddDialog(
        "hermit_3",
        {
            "You have found all the pieces!",
            "The raft has been completed",
            "I'll take my chances with the sea, over these lizards"
        }
    );

    dialogManager.AddDialog(
        "hermit_4",
        {
            "Well, I've got good news and bad news.",
            "The good news is we were picked up by a ship.",
            "The bad news is... they're pirates.",
            "I don't think they intend to let us go.",
            "Perhaps You could persuade them otherwise?",
            "I'll wait here."
        }
    );

    dialogManager.AddDialog(
        "hermit_5",
        {
            "Ha! You actually did it!",
            "The ship is ours!",
            "And to think... we were going to cross the sea on that little raft.",
            "Well, Captain...",
            "Where to?"
        }
    );

    dialogManager.AddDialog(
        "hermit_outro",
        {
            "Thanks for Playing!",
            "A Game By Joseph Hyde",
            "Linux support, mod support, and testing by Daniel Vishnevsky (Acerx-AMJ)"
        }
    );

    dialogManager.AddDialog("hermit_follow",{"I'll follow you."});

    dialogManager.AddDialog("hermit_patrol", {"I'll return to camp."});

    dialogManager.AddDialog("hermit_stay", {"I'll stay here."});

    dialogManager.AddDialog(
        "hermit_wait",
        {
            "I'll wait here."
        }
    );

}

static int GetHermitIndex()
{
    return FindHermitIndex(gNPCs);
}

static bool PlayerNearHermit(int hermitId)
{
    if (hermitId < 0) return false;
    return gNPCs[hermitId].isActive &&
           gNPCs[hermitId].isInteractable &&
           gNPCs[hermitId].CanInteract(player.position);
}

static void ToggleHermitFollow(int hermitId)
{
    if (hermitId < 0) return;

    NPC& hermit = gNPCs[hermitId];


    // toggle the follow permission
    gHermitFollowing = !gHermitFollowing;
    hermit.canFollow = gHermitFollowing;
    std::string patrolMsg = isDungeon ? "hermit_stay" : "hermit_patrol"; 
    std::string msg = gHermitFollowing ? "hermit_follow" : patrolMsg;
    gActiveNpcIndex = hermitId;
    dialogManager.StartDialog(msg);
    gNPCs[hermitId].PlayTalkLoopForSeconds(1.0f); // needed for the animation to play for some reason
    //play audio normally because playTalkLoop doesn't work.
    SoundManager::GetInstance().PlaySoundAtPosition("hermitTalk1", hermit.position, player.position, 0.0f, 3000.0f);
    
    // optional: force immediate brain switch
    hermit.hermitBrain = gHermitFollowing ? HermitBrain::Follow : HermitBrain::Patrol;

    // reset follow/path bits so it reacts immediately
    hermit.navHasPath = false;
    hermit.navPathIndex = -1;
    hermit.navPath.clear();
    hermit.navRepathTimer = hermit.navRepathCooldown; // allow immediate BFS

    // also reset patrol goal so it picks a new one when you stop following
    if (!gHermitFollowing)
    {
        if (isDungeon){
            
            
        }
        hermit.patrolHasGoal = false;
        hermit.patrolState   = HermitPatrolState::Idle;
        hermit.animIntent    = AnimIntent::Idle;
        // optional: clear target too
        hermit.target = nullptr;
        hermit.turretState = HermitTurretState::Idle;
    }
}




void EndNpcDialog()
{
    if (gActiveNpcIndex >= 0 && gActiveNpcIndex < (int)gNPCs.size())
    {
        NPC& npc = gNPCs[gActiveNpcIndex];
        npc.state = NPCState::Idle;
        npc.animMode = NPCAnimMode::None;      // optional: stop timed loop immediately
        npc.talkLoopTimeLeft = 0.0f;           // optional
    }

    dialogManager.EndDialog(); // or whatever your function is
    gActiveNpcIndex = -1;

    int hermitId = FindHermitIndex(gNPCs);
    if (hermitId != -1)
        SoundManager::GetInstance().StopSpeech(hermitId);
}



int FindHermitIndex(const std::vector<NPC>& npcs)
{
    for (int i = 0; i < (int)npcs.size(); ++i) {
        if (npcs[i].type == NPCType::Hermit) return i;
    }
    return -1;
}

void StartHermitSpeech(float length){
    int hermitId = FindHermitIndex(gNPCs);
    if (hermitId != -1) {
        SoundManager::GetInstance().StartSpeech(hermitId, "hermitSpeech", length, true);
    }
    
}



void UpdateInteractionNPC()
{
    if (journalShopUI.IsOpen()) return; //stop interaction if jouranl is open. 

    // ---- 1) If dialog is active, handle ONLY dialog logic this frame ----
    if (dialogManager.IsActive())
    {
        // Safety: if we lost the speaker, end dialog
        if (gActiveNpcIndex < 0 || gActiveNpcIndex >= (int)gNPCs.size())
        {
            EndNpcDialog();
            return;
        }

        NPC& speaker = gNPCs[gActiveNpcIndex];

        // If player walked away from the speaking NPC, end dialog
        if (!speaker.CanInteract(player.position))
        {
            EndNpcDialog();
            return;
        }

        // Advance line on E, 
        if (IsKeyPressed(KEY_E))
        {
            dialogManager.Advance();

            if (!dialogManager.IsActive())
            {
                // dialog ended
                if (speaker.type == NPCType::Hermit)
                {
                    SoundManager::GetInstance().StopSpeech(gActiveNpcIndex);

                    if (speaker.dialogId == "hermit_harpoon" && !hasHarpoon)
                    {
                        hasHarpoon = true;

                        SoundManager::GetInstance().Play("ratchet");

                        JournalData::Progress::DiscoverJournalEntry(
                            JournalData::JournalEntryID::FoundHarpoon
                        );
                    }


                    gHermitIntroDone = true;

                    if (CurrentLevelIs("River") &&
                        speaker.dialogId == "hermit_2")
                    {
                        speaker.canFollow = true;
                        gHermitFollowing = true;
                    }

                    if (CurrentLevelIs("Ship") || CurrentLevelIs("Dungeon3"))
                    {
                        if (speaker.dialogId == "hermit_5" ||
                            speaker.dialogId == "hermit_outro")
                        {
                            speaker.dialogId = "hermit_outro";
                        }
                        else
                        {
                            speaker.dialogId = "hermit_wait";
                        }

                        speaker.canFollow = false;
                        speaker.isInteractable = true;
                        gHermitFollowing = false;
                    }

                    speaker.turretState = HermitTurretState::Idle;
                    speaker.target = nullptr;
                    speaker.aimTimer = 0.0f;
                    speaker.stateTimer = 0.0f;
                }
                else if (speaker.type == NPCType::ShopKeeper)
                {
                    journalShopUI.Open();
                    ShopPortals::SpawnShopExit();
                }

            speaker.state = NPCState::Idle;
            gActiveNpcIndex = -1;
            return;
            }

            // dialog still active -> animate + audio for *current line*
            const std::string& text = dialogManager.GetCurrentLineText();
            float duration = text.length() * 0.08f;
            if (duration < 1.0f) duration = 1.0f;

            speaker.PlayTalkLoopForSeconds(duration * 2.0f);

            if (speaker.type == NPCType::Hermit)
                StartHermitSpeech(duration);
        }

        return; // IMPORTANT: don't scan NPCs while dialog is active
    }

    // ---- 2) Dialog not active: allow starting a dialog ----
    if (!IsKeyPressed(KEY_E)) return;


    int hermitId = GetHermitIndex();
    if (PlayerNearHermit(hermitId))
    {
        if (gHermitIntroDone &&
            !CurrentLevelIs("Ship") &&
            !CurrentLevelIs("Dungeon3") &&
            !(CurrentLevelIs("MiddleIsland") && raft.IsComplete()))
        {
            ToggleHermitFollow(hermitId);
            return;
        }
        // else: fall through and start dialog normally (first time)
    }

    // Find the first NPC in range (or you can pick closest later)
    for (int i = 0; i < (int)gNPCs.size(); ++i)
    {
        NPC& npc = gNPCs[i];

        if (!npc.isActive || !npc.isInteractable) continue;

        if (npc.CanInteract(player.position))
        {
            if (npc.type == NPCType::Hermit &&
                CurrentLevelIs("Ship") &&
                gKraken.isDead &&
                npc.dialogId != "hermit_outro")
            {
                npc.dialogId = "hermit_5";
            }

            dialogManager.StartDialog(npc.dialogId);
            gActiveNpcIndex = i;

            const std::string& text = dialogManager.GetCurrentLineText();
            float duration = text.length() * 0.08f;
            if (duration < 1.0f) duration = 1.0f;

            npc.PlayTalkLoopForSeconds(duration);

            if (npc.type == NPCType::Hermit)
                StartHermitSpeech(duration);

            break;

        }
    }
}


void TutorialSetup(){
    if (!first){
        hints.SetMessage("");
    }
    else{
        hints.AddHint("WASD TO MOVE");
        hints.AddHint("MOVE MOUSE TO LOOK");
        hints.AddHint("LEFT CLICK TO ATTACK");
        hints.AddHint("Q TO SWITCH WEAPONS");
        hints.AddHint("RIGHT CLICK TO BLOCK");
        hints.AddHint("SPACEBAR TO JUMP");
        hints.AddHint("HOLD SHIFT TO RUN");
        
        //setmessage E TO INTERACT when you encounter first dungeon entrance
        //Also set message to 1 TO USE HEALTH POTION when health is low and you have a health pot. This should happen every time.
        //see hintmanager.cpp update tutuorial
        hints.SetAnchor({0.5f, 0.85f});         // bottom-center
        hints.SetMaxWidthFraction(0.7f);        // wrap at 70% of screen width
        hints.SetFontScale(0.04f);             // ~3% of screen height
        hints.SetLetterSpacing(5.0f);           // pixels
        hints.SetFadeSpeeds(2.0f, 2.0f);        // fadeIn/fadeOut
        hints.SetColors(WHITE, Color {0, 0, 0, 0}, BLACK);

    }

}

void AdvanceHint(){
    
    hints.Advance();
}

void UpdateHintManager(float deltaTime){
    if (!playerInit) return;

    hints.Update(deltaTime);
    hints.UpdateTutorial();
    
}

void DrawHints(){

    hints.Draw();
}

void DrawMagicIcon(){
    //magic staff selected spell icon. 
    Texture2D currentTexture;

    if (magicStaff.magicType == MagicType::Fireball) {
        currentTexture = R.GetTexture("fireIcon");
    } else if (magicStaff.magicType == MagicType::Iceball) {
        currentTexture = R.GetTexture("iceIcon");
    }else if (magicStaff.magicType == MagicType::MagicMissile) {
        currentTexture = R.GetTexture("missileIcon");
    }else if (magicStaff.magicType == MagicType::ChainLightning){
        currentTexture = R.GetTexture("boltIcon");
    }

    int targetSize = 32;
    int marginX = 718; // distance from right screen edge
    int marginY = GetScreenHeight() - targetSize - 16;
    // Source rect: crop entire original texture
    Rectangle src = { 0.0f, 0.0f, (float)currentTexture.width, (float)currentTexture.height };

    // Destination rect: bottom-left corner, scaled to 64x64
    Rectangle dest = {
        (float)marginX,
        (float)marginY,
        (float)targetSize,
        (float)targetSize
    };

    Vector2 origin = { 0.0f, 0.0f }; // top-left origin

    DrawTexturePro(currentTexture, src, dest, origin, 0.0f, WHITE);
}

// Fills a trapezoid up to t (0..1) with a slanted side preserved.
// TL,TR,BR,BL define the full bar polygon in screen space.
void DrawTrapezoidFill(Vector2 TL, Vector2 TR, Vector2 BR, Vector2 BL, float t, Color colFill, Color colBack) {
    // back
    DrawTriangle(TL, TR, BR, colBack);
    DrawTriangle(TL, BR, BL, colBack);

    // current right edge obtained by interpolating along top/bottom edges
    Vector2 CUR_TOP = LerpV2(TL, TR, t);
    Vector2 CUR_BOT = LerpV2(BL, BR, t);

    // filled quad: TL -> CUR_TOP -> CUR_BOT -> BL
    DrawTriangle(TL, CUR_TOP, CUR_BOT, colFill);
    DrawTriangle(TL, CUR_BOT, BL,     colFill);
}


void DrawTrapezoidBar(float x, float y, float value, float maxValue, const BarStyle& style) {
    //reusable function for making trapezoid health/mana/stamina bars. 
    float t = (maxValue > 0.0f) ? Clamp01(value / maxValue) : 0.0f;

    // Build trapezoid corners (vertical on one side, slanted on the other)
    Vector2 TL, TR, BR, BL;
    if (style.slantSide == SlantSide::Right) {
        TL = { x,               y };
        BL = { x,               y + style.height };
        TR = { x + style.width, y };
        BR = { x + style.width - style.slant, y + style.height };
    } else { // left slanted
        TL = { x + style.slant, y };
        BL = { x,               y + style.height };
        TR = { x + style.width, y };
        BR = { x + style.width, y + style.height };
    }

    // Drop shadow (simple offset re-draw)
    if (style.shadow) {
        Vector2 sTL = {TL.x + style.shadowOffset.x, TL.y + style.shadowOffset.y};
        Vector2 sTR = {TR.x + style.shadowOffset.x, TR.y + style.shadowOffset.y};
        Vector2 sBR = {BR.x + style.shadowOffset.x, BR.y + style.shadowOffset.y};
        Vector2 sBL = {BL.x + style.shadowOffset.x, BL.y + style.shadowOffset.y};
        DrawTrapezoidFill(sTL, sTR, sBR, sBL, 1.0f, ColorAlpha(BLACK, style.shadowAlpha), BLANK);
    }

    // Base fill color from low→high gradient
    Color fill = ColorLerpFast(style.lowColor, style.highColor, t);

    // Optional low-HP (or low resource) pulse
    if (style.pulseWhenLow && t < style.pulseThreshold) {
        float p = sinf(GetTime()*style.pulseRate)*0.5f + 0.5f; // 0..1
        fill = ColorLerpFast(fill, style.pulseTarget, p*0.6f);
    }

    // Draw bar (back + filled portion)
    DrawTrapezoidFill(TL, TR, BR, BL, t, fill, style.back);

    // Optional gloss (top band)
    if (style.gloss) {
        float gh = style.height * 0.45f;
        // a simple rounded rect gloss looks good enough on top
        Rectangle gloss = { fminf(TL.x, BL.x), y, style.width - 2, gh };
        DrawRectangleRounded(gloss, 0.85f, 8, ColorAlpha(WHITE, 0.25f));
    }

    // Outline
    DrawLineEx(TL, TR, style.outlineThickness, style.outline);
    DrawLineEx(TR, BR, style.outlineThickness, style.outline);
    DrawLineEx(BR, BL, style.outlineThickness, style.outline);
    DrawLineEx(BL, TL, style.outlineThickness, style.outline);
}

void DrawHUDBars(const Player& player) {

    float stamina = player.stamina;
    float staminaMax = player.maxStamina;
    float mana = player.currentMana;
    float manaMax = player.maxMana;

    // ---------- persistent display values ----------
    static bool  init = true;
    static float hpDisp   = 0.0f;
    static float manaDisp = 0.0f;
    static float stamDisp = 0.0f;

    float dt = GetFrameTime();

    if (init) { //Start the game with bars filled
        hpDisp   = (float)player.currentHealth;
        manaDisp = mana;
        stamDisp = stamina;
        init = false; //now lerp the bars if the values change. 
    }

    // Clamp targets in case something goes out of range
    float hpTarget   = (float)player.currentHealth;
    hpTarget   = fminf(hpTarget, (float)player.maxHealth);
    float manaTarget = fminf(mana,    manaMax);
    float stamTarget = fminf(stamina, staminaMax);

    // ---------- smoothing ----------
    // Pick lambdas per bar (feel tuning):
    hpDisp   = LerpExp(hpDisp,   hpTarget,   12.0f,  dt);   
    manaDisp = LerpExp(manaDisp, manaTarget, 12.0f, dt);   
    stamDisp = LerpExp(stamDisp, stamTarget, 18.0f, dt);   

    //snap when super close to kill shimmer
    auto snapClose = [](float &v, float t, float eps){ if (fabsf(v - t) < eps) v = t; };
    snapClose(hpDisp,   hpTarget,   0.1f);
    snapClose(manaDisp, manaTarget, 0.1f);
    snapClose(stamDisp, stamTarget, 0.1f);

    //OverHealth
    BarStyle overHealth;
    overHealth.width   = 300.0f;
    overHealth.height  = 18.0f;         
    overHealth.slant   = 14.0f;
    overHealth.slantSide = SlantSide::Right;
    overHealth.back = {0, 0, 0, 0};
    overHealth.lowColor  = { 255, 220, 60, 160 };
    overHealth.highColor = { 255, 220, 60, 160 };
    overHealth.pulseWhenLow = false;
    overHealth.outlineThickness = 2.0f;
    overHealth.outline = YELLOW;

    // Health (full height)
    BarStyle hp;
    hp.width   = 300.0f;
    hp.height  = 15.0f;         
    hp.slant   = 14.0f;
    hp.slantSide = SlantSide::Right;
    hp.lowColor  = {220,40,40,255};
    hp.highColor = {50,220,90,255};
    hp.pulseWhenLow = true;
    hp.outlineThickness = 2.0f;
    hp.outline = hp.highColor;

    // Mana 
    BarStyle manaBar = hp;
    manaBar.height  = hp.height;     
    manaBar.slant   = hp.slant;       
    manaBar.lowColor  = {0,150,255,120};
    manaBar.highColor = {0,150,255,255};
    manaBar.pulseWhenLow = false;
    manaBar.outlineThickness = 1.5f;         
    manaBar.outline = manaBar.highColor;

    // Stamina 
    BarStyle stam = hp;
    stam.height  = hp.height;
    stam.slant   = hp.slant;
    stam.lowColor  = {200,200,200, 120};
    stam.highColor = {200,200,200,255};
    stam.pulseWhenLow = false;
    stam.outlineThickness = 1.5f;
    stam.outline = stam.highColor;

    //Position the bars on screen
    float baseY   = 22.0f;
    //float aspect = (float)GetScreenWidth() / (float)GetScreenHeight();
    float xCenter = baseY + hp.width / 2.f;
 
    // Vertical spacing between bars 
    float gap = 8.0f;

    // Compute left x so bars are centered around xCenter
    auto leftX = [&](float width){ return xCenter - width * 0.5f; };

    // Order: Health (top) → Mana (middle) → Stamina (bottom), all slanted RIGHT
    float yHP     = baseY;
    float yMana   = yHP   + hp.height   + gap;
    float yStam   = yMana + manaBar.height + gap;

    float flash = Clamp01(player.hitTimer / 0.15f);   
    // Shift the whole gradient toward red for the flash duration, when taking damage
    hp.lowColor  = ColorLerpFast(hp.lowColor,  RED, flash);
    hp.highColor = ColorLerpFast(hp.highColor, RED, flash);


    float displayedHealth = hpDisp; // your lerped display value

    float baseHealth = std::min(displayedHealth, 100.0f);
    DrawTrapezoidBar(leftX(hp.width), yHP, baseHealth, 100.0f, hp);

    if (displayedHealth > 100.0f) {
        float bonusHealth = displayedHealth - 100.0f;
        DrawTrapezoidBar(leftX(hp.width), yHP, bonusHealth, 100.0f, overHealth);
    }

    // if (player.currentHealth > 100.0f){
    //     DrawTrapezoidBar(leftX(hp.width),   yHP,   hpDisp,   (float)player.maxHealth, overHealth);
    // }else{
    //     DrawTrapezoidBar(leftX(hp.width),   yHP,   hpDisp,   (float)player.maxHealth, hp);
    // }


    DrawTrapezoidBar(leftX(manaBar.width), yMana, manaDisp, manaMax,manaBar);
    DrawTrapezoidBar(leftX(stam.width), yStam, stamDisp, staminaMax,stam);
}

static void ToggleMods()
{
    if (levelLoaded) return;

    // Load custom levels if we haven't already.
    if (!GameSettings::useMods && modLevels.empty())
    {
        modLevels = LoadModLevels();

        if (modLevels.empty())
        {
            TraceLog(LOG_WARNING, "No mod levels found.");
            return;
        }
    }

    GameSettings::useMods = !GameSettings::useMods;

    // Reset runtime progression
    ClearCollected();

    // Load the appropriate save file.
    save = SaveGame::Load();

    if (GameSettings::useMods)
    {
        SaveGame::UnlockAllLevels();

    }

    SaveGame::LoadPlayerData();
    SaveGame::LoadJournalData();

    auto& levels = GetActiveLevels();

    levelIndex = std::clamp(
        save.levelIndex, 0, (int)levels.size() - 1);

    // Reset and rebuild level previews.
    gMenu.currentPreview = nullptr;
    gMenu.showPreview = false;

    MainMenu::gLevelPreviews = BuildLevelPreviews(true);
    MainMenu::SetCurrentPreview(levelIndex);

    TraceLog(LOG_INFO, "Mods %s",
        GameSettings::useMods ? "enabled" : "disabled");
}



void UpdateMenu(Camera& camera, float dt)
{
    (void)camera;
    if (currentGameState != GameState::Menu) return;
    auto& levels = GetActiveLevels();
    // Keep your Escape behavior here (since it touches CameraSystem + game state)
    if (IsKeyPressed(KEY_ESCAPE) && levelLoaded)
    {
        auto& levels = GetActiveLevels();
        DisableCursor();
        currentGameState = GameState::Playing;
        drawCeiling = levels[levelIndex].hasCeiling; //turn the ceiling back on if there is one. 
        CameraSystem::Get().StopCinematic();
        player.canMove = true;
        return;
    }

    // MUST use the same constants as in main_menu.cpp
    float baseY = 375.0f;
    float gapY  = 75.0f;
    float btnW  = 320.0f;
    float btnH  = 66.0f; 
    int menuX = GetScreenWidth() / 2.0f - btnW / 2.0f;

    MainMenu::Layout layout = gMenu.showOptions ? MainMenu::ComputeOptionsLayout(menuX, baseY, gapY, btnW, btnH) : 
    MainMenu::ComputeLayout(menuX, baseY, gapY, btnW, btnH);
    int oCount = gMenu.showOptions ? 8 : 5;
    MainMenu::Action a = MainMenu::Update(gMenu, dt, oCount, levelIndex, (int)levels.size(), layout);

    if (gMenu.showOptions)
    {
        CameraSystem::Get().SetFOV(GameSettings::fovY);
    }
        

    if (a == MainMenu::Action::StartGame)
    {
        //fade out of menu, init level is called from update fade just like level switching. Remember to set PendingLevelIndex to not -1
        gFadePhase = FadePhase::FadingOut;
        pendingLevelIndex = levelIndex;
    }
    else if (a == MainMenu::Action::Resume){
        DisableCursor();
        drawCeiling = levels[gCurrentLevelIndex].hasCeiling; //turn ceiling back on if there is one. 
        currentGameState = GameState::Playing;
        CameraSystem::Get().StopCinematic();
        return;

    }else if (a == MainMenu::Action::Quit)
    {
        currentGameState = GameState::Quit;

    }else if (a == MainMenu::Action::Back){
        gMenu.showOptions = false;
        gMenu.showMenu = true;
        
    }else if (a == MainMenu::Action::ToggleMods){
        ToggleMods();
        return;

    }else if (a == MainMenu::Action::DeleteSave){

        DebugConsole::CommandClearSave();

        if (levelLoaded)
        {
            player.carriedBox = nullptr;
            player.isCarrying = false;

            levelLoaded = false;
            playerInit = false;
            gCurrentLevelIndex = 0;
            previousLevelIndex = 0;
            pendingLevelIndex = -1;

            InitMenuLevel(campaignLevels[0]);
        }

        if (GameSettings::useMods)
        {
            SaveGame::UnlockAllLevels();
        }

        SaveGame::LoadPlayerData();
        SaveGame::LoadJournalData();

        levelIndex = save.levelIndex;

        gMenu.currentPreview = nullptr;
        gMenu.showPreview = false;
        gMenu.showOptions = false;
        gMenu.showMenu = true;

        MainMenu::gLevelPreviews = BuildLevelPreviews(true);
        MainMenu::SetCurrentPreview(levelIndex);

        return;
    }
    
}


void DrawTimer(float ElapsedTime){
    int minutes = (int)(ElapsedTime / 60.0f);
    int seconds = (int)ElapsedTime % 60;

    char buffer[16];
    sprintf(buffer, "Time: %02d:%02d", minutes, seconds);

    DrawText(buffer, GetScreenWidth()-150, 15, 20, WHITE); 
}

void SpawnSwordSlash(Vector2 startPos)
{
    SlashEffect slash;
    slash.active = true;
    slash.pos = startPos;

    // Moves down and left across the screen
    slash.velocity = { -260.0f, 180.0f };

    slash.timer = 0.0f;
    slash.lifetime = 0.40f;

    slash.length = 650.0f;
    slash.thickness = 12.0f;
    slash.arcAmount = 28.0f;

    slash.color = { 255, 255, 255, 100 };  //90 90

    gSlashEffects.push_back(slash);

}

void RemoveSlashEffects(){
    gSlashEffects.erase(
        std::remove_if(gSlashEffects.begin(), gSlashEffects.end(),
            [](const SlashEffect& s) { return !s.active; }),
        gSlashEffects.end()
    );
}

static Vector2 QuadBezier(Vector2 a, Vector2 b, Vector2 c, float t)
{
    float u = 1.0f - t;

    return {
        u*u*a.x + 2.0f*u*t*b.x + t*t*c.x,
        u*u*a.y + 2.0f*u*t*b.y + t*t*c.y
    };
}

void UpdateSwordSlash(SlashEffect& slash, float dt)
{
    if (!slash.active) return;

    slash.timer += dt;
    

    if (slash.timer >= slash.lifetime)
    {
        slash.active = false;
        return;
    }

    slash.pos.x += slash.velocity.x * dt;
    slash.pos.y += slash.velocity.y * dt;


}

void DrawSwordSlash(SlashEffect& slash)
{
    if (!slash.active) return;

    float lifeT = slash.timer / slash.lifetime;
    float lifeAlpha = 1.0f - lifeT;

    // Optional: fade a little softer
    lifeAlpha *= lifeAlpha;

    Vector2 head = slash.pos;

    Vector2 tail;
    Vector2 mid;

    if (slash.verticalLine)
    {
        // Straight vertical stab line.
        // Tail below head, so the bright head appears toward the top.
        tail = {
            slash.pos.x,
            slash.pos.y - slash.length
        };

        mid = {
            (head.x + tail.x) * 0.5f,
            (head.y + tail.y) * 0.7f
        };
    }
    else
    {
        float xDir = slash.mirrorX ? -1.0f : 1.0f;

        tail = {
            slash.pos.x + slash.length * xDir,
            slash.pos.y - slash.length * 0.65f
        };

        mid = {
            (head.x + tail.x) * 0.5f - slash.arcAmount * xDir,
            (head.y + tail.y) * 0.5f - slash.arcAmount
        };
    }

    const int segments = 16;
    Vector2 prev = head;

    for (int i = 1; i <= segments; i++)
    {
        float t = (float)i / (float)segments;
        Vector2 cur = QuadBezier(head, mid, tail, t);

        // Brighter near the moving head, dimmer toward the tail
        float headFade = 1.0f - t;

        // Thick in middle, thin at ends
        float widthShape = sinf(t * PI);
        float thick = 2.0f + (slash.thickness - 2.0f) * widthShape;

        Color c = slash.color;
        c.a = (unsigned char)(255.0f * lifeAlpha * headFade);

        DrawLineEx(prev, cur, thick, c);
        prev = cur;
    }
}


static void LayoutWeaponBar()
{
    // keep your original X
    gWeaponBar.position = { 476.0f, (float)GetScreenHeight() - 80.0f };
}

void InitWeaponBar()
{
    gWeaponBar.slotSize = 64;
    gWeaponBar.spacing  = 8;

    gWeaponBar.slots = {{
        { WeaponType::Sword,       "swordIcon",       nullptr },
        { WeaponType::Crossbow,    "crossbowIcon",    &hasCrossbow },
        { WeaponType::Blunderbuss, "blunderbussIcon", &hasBlunderbuss },
        { WeaponType::MagicStaff,  "staffIcon",       &hasStaff }
    }};

    LayoutWeaponBar(); // do initial placement using current screen size
}

void UpdateWeaponBarLayoutOnResize()
{
    static int lastW = GetScreenWidth();
    static int lastH = GetScreenHeight();

    int w = GetScreenWidth();
    int h = GetScreenHeight();

    if (w != lastW || h != lastH)
    {
        LayoutWeaponBar();
        lastW = w;
        lastH = h;
    }
}


void WeaponBar::Draw(WeaponType activeWeapon) const
{
    for (int i = 0; i < (int)slots.size(); ++i)
    {
        const WeaponSlot& slot = slots[i];
        bool isActive = (slot.type == activeWeapon);

        Rectangle box = {
            position.x + i * (slotSize + spacing),
            position.y,
            slotSize,
            slotSize
        };

        DrawRectangleRec(box, (Color){20, 20, 20, 180});
        DrawRectangleLinesEx(box, 2, isActive ? GOLD : DARKGRAY);

        // locked?
        if (slot.unlocked && !(*slot.unlocked))
        {
            DrawRectangleRec(box, (Color){0,0,0,160});
            continue;
        }

        Texture2D tex = R.GetTexture(slot.iconKey); // by value = safe
        if (tex.id == 0) continue;

        float scale = slotSize / (float)tex.width;
        Vector2 p = {
            box.x + slotSize*0.5f - tex.width*scale*0.5f,
            box.y + slotSize*0.5f - tex.height*scale*0.5f
        };

        DrawTextureEx(tex, p, 0.0f, scale, WHITE);

        if (slot.type == WeaponType::MagicStaff)
        {
            //Draw a "T" in the corner of staff icon indicating how to switch spells. 
            int spellCount = hasFireball + hasIce + hasMissile + hasLightning;

            if (spellCount > 1)
            {
                auto& font = R.GetFont("Pieces");

                DrawTextEx(font, "T",
                    Vector2{box.x + 4.0f, box.y},
                    27, 1, WHITE);
            }
        }
    }
}


void SpawnSwordSlashForAttack(SwordAttackType attackType)
{
    SlashEffect slash;
    slash.active = true;

    slash.timer = 0.0f;
    slash.lifetime = 0.40f;

    slash.length = 650.0f;
    slash.thickness = 12.0f;
    slash.arcAmount = 28.0f;

    slash.color = { 255, 255, 255, 100 };

    switch (attackType)
    {
        case SwordAttackType::RightSlash:
        {
            // Starts right-ish and moves down-left
            slash.pos = {
                GetScreenWidth() * 0.60f,
                GetScreenHeight() * 0.70f
            };

            slash.velocity = { -260.0f, 180.0f };
            slash.mirrorX = false;
        } break;

        case SwordAttackType::LeftSlash:
        {
            // Starts left-ish and moves down-right
            slash.pos = {
                GetScreenWidth() * 0.50f,
                GetScreenHeight() * 0.70f
            };

            slash.velocity = { 260.0f, 180.0f };
            slash.mirrorX = true;

            // If your slash curve bends the wrong way, flip this too
            //slash.arcAmount = 28.0f;
        } break;

        case SwordAttackType::Stab:
        {
            slash.pos = {
                GetScreenWidth() * 0.57f,
                GetScreenHeight() * 0.62f
            };

            slash.velocity = { 0.0f, -80.0f };

            slash.length = 100.0f;
            slash.thickness = 8.0f;
            slash.arcAmount = 0.0f;
            slash.mirrorX = false;
            slash.verticalLine = true;
        } break;
    }

    gSlashEffects.push_back(slash);
}

void UpdateLoadingScreen(float progress, const char* message)
{

    levelLoadProgress = Clamp(progress, 0.0f, 1.0f);

    BeginDrawing();
    ClearBackground(BLACK);

    const float barWidth = 500.0f;
    const float barHeight = 24.0f;
    const float barX = (GetScreenWidth() - barWidth) * 0.5f;
    const float barY = GetScreenHeight() * 0.65f;
    Font font = R.GetFont("Pieces");

    // --- Smaller progress message ---
    const float messageFontSize = 34.0f;
    const float messageSpacing = 2.0f;

    Vector2 messageSize = MeasureTextEx(
        font,
        message,
        messageFontSize,
        messageSpacing
    );

    Vector2 messagePosition = {
        (GetScreenWidth() - messageSize.x) * 0.5f,
        barY - 45.0f
    };

    DrawTextEx(
        font,
        message,
        messagePosition,
        messageFontSize,
        messageSpacing,
        RAYWHITE
    );

    DrawRectangleLinesEx(
        {barX, barY, barWidth, barHeight},
        2.0f,
        RAYWHITE
    );

    DrawRectangleRec(
        {
            barX + 4.0f,
            barY + 4.0f,
            (barWidth - 8.0f) * levelLoadProgress,
            barHeight - 8.0f
        },
        RAYWHITE
    );

    EndDrawing();
}


void DrawUI(){
    //draw player hud and UI elements
    DrawHUDBars(player);
    gWeaponBar.Draw(player.activeWeapon);
    if (player.activeWeapon == WeaponType::MagicStaff) DrawMagicIcon();
    auto& pieces = R.GetFont("Pieces"); 
    std::string goldText = TextFormat("GOLD: %d", (int)std::round(player.displayedGold));
    DrawTextEx(pieces, goldText.c_str(), { 22.0f, 100.f }, 30.0f, 1.0f, GOLD);
    player.inventory.DrawInventoryUIWithIcons(itemTextures, slotOrder, 20, GetScreenHeight() - 80, 64, 
        player.hasGoldKey, player.hasSilverKey, player.hasSkeletonKey); //this is pretty dumb
    DrawHints();
    if (dialogManager.IsActive()) dialogManager.Draw();
    DrawReticle(player.activeWeapon);
}
