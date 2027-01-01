#include "lighting.h"
#include "raylib.h"
#include "pathfinding.h"
#include "dungeonGeneration.h"
#include "raymath.h"
#include "cfloat"
#include "stdint.h"
#include "world.h"
#include "utilities.h"
#include "dungeonColors.h"
#include "ui.h"
#include "game_settings.h"
#include "switch_tile.h"

using namespace dungeonColors;

BakedLightmap gDynamic; 
BakedLightmap gWallDynamic;

static std::vector<Color> gStaticBase;   // same w*h as gDynamic
std::vector<Color> gStaticWallBase;

std::vector<int> StaticLightIndices;

//lighting control
LightingConfig lightConfig =
{
    0.1f, //0.15f // ambient //dark on youtube but anything higher is too orange. 
    0.7f,   //0.8 dynStrength

    2100.0f,  // staticRadius
    0.4f,     // staticIntensity
    {1.0f, 0.7f, 0.4f}, // staticColor

    //ORIGINAL
    { 0.45f, 0.55f, 1.0f },  // cold blue outer falloff
    { 1.0f, 0.55f, 0.25f },  // warm torch center

    400.0f,   // dynamicRange
    0.5f,     // dynamicIntensity
    {1.0f, 0.3f, 0.0f},   // dynamicFireColor
    {0.0f, 0.7f, 1.0f},   // dynamicIceColor

    {1.0f, 0.7f, 0.4f},   // playerColor
    200.0f,               // playerRadius
    0.1f,                 // playerIntensity

    7,        // losNumRays
    0.25f,    // losSpreadFrac
    120.0f,   // losOriginY
    120.0f,   // losTargetY
    0.005f,    // losEpsilonFrac

    //tonemap
    1.0, //1.25 dungeon exposure
    0.9 //outside exposure
};


TorchColorCombo GetTorchColorComboForLevel(std::string_view levelName)
{
    // Default blue/orange dungeon lighting
    TorchColorCombo combo;
    combo.edgeColor = Vector3{ 0.45f, 0.55f, 1.0f };
    combo.coreColor = Vector3{ 1.0f, 0.55f, 0.25f };

    if (levelName == "Dungeon7")
    {
        combo.edgeColor = Vector3{ 0.15f, 0.65f, 0.25f }; // sickly green edge
        combo.coreColor = Vector3{ 0.70f, 1.00f, 0.35f }; // bright green core
    }
    else if (levelName == "Dungeon10")
    {
        // combo.edgeColor = Vector3{ 0.70f, 0.10f, 0.05f }; // red falloff
        // combo.coreColor = Vector3{ 1.00f, 0.45f, 0.10f }; // orange fire core
    }
    else if (levelName == "Dungeon9")
    {
        combo.edgeColor = Vector3{ 0.70f, 0.10f, 0.05f }; // red falloff
        combo.coreColor = Vector3{ 1.00f, 0.45f, 0.10f }; // orange fire core
    }
    else if (levelName == "Shop")
    {
        combo.edgeColor = Vector3{ 0.45f, 0.55f, 1.0f };
        combo.coreColor = Vector3{ 1.0f, 0.55f, 0.25f };
        // combo.coreColor = Vector3{ 1.00f, 0.88f, 0.72f };
        // combo.edgeColor = Vector3{ 0.58f, 0.68f, 1.00f };
    }

    return combo;
}

void ApplyLevelLighting(std::string_view levelName)
{

    if (levelName == "Ship"){
        lightConfig.ambient = 0.4f;
    }else{
        lightConfig.ambient = 0.1f;
    }

    TorchColorCombo combo = GetTorchColorComboForLevel(levelName);

    lightConfig.edgeColor = combo.edgeColor;
    lightConfig.coreColor = combo.coreColor;

    if (levelName == "Shop"){
        lightConfig.staticIntensity = 0.6f;
        lightConfig.staticRadius = 2500.0f;
    }else{
        lightConfig.staticRadius = 2100.0f;  // staticRadius
        lightConfig.staticIntensity = 0.4f;    // staticIntensity
    }

    // Keep these global/default unless you also want per-level intensity/range.
    // lightConfig.staticIntensity = 1.0f;
    // lightConfig.staticRadius = 3000.0f;
}




LightSource MakeStaticTorch(Vector3 pos) { //init static light params
    LightSource L;
    L.position  = pos;
    //L.colorTint = lightConfig.staticColor;
    L.edgeColor = lightConfig.edgeColor;
    L.coreColor = lightConfig.coreColor;
    L.intensity = lightConfig.staticIntensity;
    L.range     = lightConfig.staticRadius;
    L.lifeTime  = -1; // infinite
    L.type      = LightType::StaticFire;
    return L;
}

Vector3 BulletGlowColor(float age)
{
    float t = Clamp(age / 0.5f, 0.0f, 1.0f);

    Color heat = ColorFromHSV(
        Lerp(45.0f, 10.0f, t),
        Lerp(0.65f, 1.0f, t),
        1.0f
    );

    return {
        heat.r / 255.0f,
        heat.g / 255.0f,
        heat.b / 255.0f
    };
}

void GatherFrameLights() {
    frameLights.clear();
    frameLights.reserve(activeBullets.size()); // upper bound
    bool bulletLightTaken = false; //only light the first blunderbuss bullet. 

    for (const Bullet& b : activeBullets) {
        if (!b.light.active) continue;

        bool defaultBullet = (b.type == BulletType::Default);

        LightSample s;
        s.color     = b.light.color;
        s.range     = b.light.range;
        s.intensity = b.light.intensity;

        if (defaultBullet) {
            s.intensity = 0.0f;

            if (b.exploded) {

                float impactSpeed = Vector3Length(b.velocity);
                
                float fullSparkSpeed = 1700.0f;
                float sparkSpeedThreshold = fullSparkSpeed/2;

                if (impactSpeed > sparkSpeedThreshold) {
                    float sparkStrength = Clamp((impactSpeed - sparkSpeedThreshold) / (fullSparkSpeed - sparkSpeedThreshold), 0.0f, 1.0f);
                    float fade = Clamp(1.0f - b.light.age / 0.1f, 0.0f, 1.0f);
                    s.color = { 1.0f, 0.65f, 0.15f };
                    s.range = 100.0f;
                    s.intensity = sparkStrength * fade;
                    s.glowRadius = 10.0f;
                    s.glowIntensity = sparkStrength * fade;
                    
                }

            } else {
                float t = Clamp(b.age / 1.5f, 0.0f, 1.0f);
                s.color = BulletGlowColor(b.age);
                s.glowRadius = 25.0f;
                s.glowIntensity = 1.0f - t;

                if (!bulletLightTaken && t < 1.0f) {
                    s.intensity = 1.0f - t;
                    bulletLightTaken = true;
                }
            }
        } else {
            if (b.light.age > 0.75) continue; //wait to stop lights 
            // Fire / Ice // fade after explosion. b.light.age starts updating once the bullet is exploded. 
            float fade = Clamp((0.75f - b.light.age) / 0.5f, 0.0f, 1.0f);
            s.glowRadius = 100.0f;
            s.glowIntensity = fade;
            s.intensity *= fade;
            s.range = s.range * 2; //increase light range when exploding.
        }
        

        s.pos = b.light.detached ? b.light.posWhenDetached
                                 : b.GetPosition();

        // sanity checks (avoid NaN/zero range)
        if (s.range > 0.f && isfinite(s.range) &&
            isfinite(s.pos.x) && isfinite(s.pos.y) && isfinite(s.pos.z)) {
            frameLights.push_back(s);
        }
    }

    for (const MagicMissile& missile : activeMagicMissiles)
    {
        bool exploding = missile.explosionLightTimer > 0.0f;
        if (!missile.active && !exploding) continue;

        LightSample s;
        s.pos = missile.position;
        s.color = { 0.65f, 0.25f, 1.0f };

        float fade = exploding ? Clamp(missile.explosionLightTimer / 0.2f, 0.0f, 1.0f) : Clamp((2.0f - missile.age) / 0.5f, 0.0f, 1.0f);

        s.range = exploding ? 800.0f : 500.0f;
        s.intensity = missile.carriesLight ? (exploding ? 1.0f : 0.25f) * fade : 0.0f;

        s.glowRadius = exploding ? 60.0f : 20.0f;
        s.glowIntensity = fade;

        frameLights.push_back(s);
    }

    for (const ChainLightning& lightning : activeChainLightnings) {
        for (const LightningBolt& bolt : lightning.GetBolts()) {
            //float fade = Clamp(1.0f - bolt.age / bolt.lifetime, 0.0f, 1.0f);
            float fade = Clamp(1.0f - bolt.age / bolt.lightLifetime, 0.0f, 1.0f);
            //start light
            LightSample sl{};
            sl.pos = bolt.start;
            sl.color = { 0.4f, 0.65f, 1.0f };
            sl.range = 800.0f;
            sl.intensity = fade;

            frameLights.push_back(sl);

            //end collision light
            LightSample s{};
            s.pos = bolt.end;
            s.color = { 0.4f, 0.65f, 1.0f };
            s.range = 300.0f;
            s.intensity = fade;

            frameLights.push_back(s);

            //intermediate lights
            float length = Vector3Distance(bolt.start, bolt.end);
            int interiorLights = std::max(0, static_cast<int>(std::ceil(length / 1000.0f)) - 1);

            for (int i = 1; i <= interiorLights; ++i) {
                float t = static_cast<float>(i) / (interiorLights + 1);
                s.pos = Vector3Lerp(bolt.start, bolt.end, t);
                frameLights.push_back(s);
            }
        }
    }

    for (const Character* enemy : enemyPtrs){
        if (!enemy) continue;
        if (enemy->type != CharacterType::Bug) continue;

        LightSample s;
        s.pos = enemy->position;
        //s.color = {1.0f, 0.196f, 0.196f}; //red
        s.color = {0.196f, 0.65f, 1.0f};
        s.range = 400.0f;
        s.intensity = 0.5f;
        

        const float charge = enemy->state == CharacterState::Attack
            ? Clamp(enemy->stateTimer / enemy->attackChargeTime, 0.0f, 1.0f)
            : 0.0f;

        s.glowRadius = Lerp(1.0f, 50.0f, charge);
        s.glowIntensity = Lerp(0.8f, 1.0f, charge);


        if (enemy->isDead)
        {
            constexpr float swellTime = 0.20f;
            constexpr float popTime = 0.44f;

            const float t = enemy->deathTimer;
            if (t >= popTime)
                continue;

            const float swell = Clamp(t / swellTime, 0.0f, 1.0f);
            const float fade = 1.0f - Clamp(
                (t - swellTime) / (popTime - swellTime), 0.0f, 1.0f);
            const float flash = fade * fade;

            s.glowRadius    = Lerp(25.0f, 90.0f, swell) * fade;
            s.glowIntensity = Lerp(0.8f, 1.0f, swell) * flash;
            s.range         = Lerp(800.0f, 1600.0f, swell) * fade;
            s.intensity     = Lerp(s.intensity, 2.0f, swell) * flash;
        }

        frameLights.push_back(s);
        
    }


    // Crystal switches
    for (const SwitchTile& st : switches)
    {
        if (st.kind != SwitchKind::CrystalSwitch) continue;

        LightSample s;

        s.pos = st.position;
        s.pos.y += 150.0f;

        if (st.triggered)
        {
            // Powered - bright sky blue
            s.color = { 0.4f, 0.75f, 1.0f };
            s.range = 500.0f;
            s.intensity = 1.5f;

            s.glowRadius = 60.0f;
            s.glowIntensity = 1.0f;
        }
        else
        {
            // Dormant - subtle pulsing violet
            float pulse = (sinf(GetTime() * 2.5f) + 1.0f) * 0.5f;

            s.color = { 0.65f, 0.2f, 1.0f };
            s.range = 300.0f;
            s.intensity = 0.1f + pulse * 0.3f;

            s.glowRadius = 30.0f + pulse * 20.0f;
            s.glowIntensity = 0.1f + pulse * 0.4f;
        }

        frameLights.push_back(s);
    }

}




static inline bool RectsIntersectInclusive(const RectI& a, const RectI& b)
{
    return !(a.x1 < b.x0 || a.x0 > b.x1 || a.y1 < b.y0 || a.y0 > b.y1);
}

static inline RectI IntersectInclusive(const RectI& a, const RectI& b)
{
    RectI r;
    r.x0 = std::max(a.x0, b.x0);
    r.y0 = std::max(a.y0, b.y0);
    r.x1 = std::min(a.x1, b.x1);
    r.y1 = std::min(a.y1, b.y1);
    return r;
}

bool IsWallLightmapTexel(
    int texelX,
    int texelY,
    int bufferWidth,
    int bufferHeight)
{
    if (bufferWidth <= 0 || bufferHeight <= 0 ||
        dungeonWidth <= 0 || dungeonHeight <= 0)
    {
        return false;
    }

    // Convert lightmap texel to the world-oriented dungeon tile.
    int worldTileX =
        (texelX * dungeonWidth) / bufferWidth;

    int worldTileZ =
        (texelY * dungeonHeight) / bufferHeight;

    worldTileX = Clamp(
        worldTileX,
        0,
        dungeonWidth - 1
    );

    worldTileZ = Clamp(
        worldTileZ,
        0,
        dungeonHeight - 1
    );

    // The dungeon PNG axes are reversed relative to the lightmap.
    const int imageX =
        dungeonWidth - 1 - worldTileX;

    const int imageY =
        dungeonHeight - 1 - worldTileZ;

    const Color tileColor =
        dungeonPixels[imageY * dungeonWidth + imageX];
    
    return IsWallColor(tileColor);
}

void StampLight_StaticBase_Subtile2x2_ToBuffer_Clipped(std::vector<Color>& outBuf, int bufW, int bufH,
                                                       const Vector3& lightPos, float radius, Color color,
                                                       const RectI& clip)
{

    if ((int)outBuf.size() != bufW * bufH)
        outBuf.assign((size_t)bufW * bufH, (Color){0,0,0,255});

    // Clamp clip to buffer (defensive)
    RectI clipC = clip;
    clipC.x0 = std::max(0, std::min(clipC.x0, bufW - 1));
    clipC.y0 = std::max(0, std::min(clipC.y0, bufH - 1));
    clipC.x1 = std::max(0, std::min(clipC.x1, bufW - 1));
    clipC.y1 = std::max(0, std::min(clipC.y1, bufH - 1));
    if (clipC.x0 > clipC.x1 || clipC.y0 > clipC.y1) return;

    const int tppX = bufW / dungeonWidth;   // texels-per-tile (X)
    const int tppZ = bufH / dungeonHeight;  // texels-per-tile (Z)

    const int lx = (int)floorf((lightPos.x - gDynamic.minX) / tileSize);
    const int lz = (int)floorf((lightPos.z - gDynamic.minZ) / tileSize);
    const int R  = (int)ceilf(radius / tileSize);
    const float r2 = radius * radius;

    const int tx0 = std::max(0,              lx - R), tx1 = std::min(dungeonWidth  - 1, lx + R);
    const int tz0 = std::max(0,              lz - R), tz1 = std::min(dungeonHeight - 1, lz + R);

    for (int tz = tz0; tz <= tz1; ++tz)
    {
        for (int tx = tx0; tx <= tx1; ++tx)
        {
            // Tile texel bounds (inclusive)
            const int tileX0 = tx * tppX;
            const int tileX1 = tileX0 + tppX - 1;
            const int tileY0 = tz * tppZ;
            const int tileY1 = tileY0 + tppZ - 1;

            // Early reject: tile doesn't overlap the clip region at all
            RectI tileRect{ tileX0, tileY0, tileX1, tileY1 };
            if (!RectsIntersectInclusive(tileRect, clipC))
                continue;

            const float cx = gDynamic.minX + (tx + 0.5f) * tileSize;
            const float cz = gDynamic.minZ + (tz + 0.5f) * tileSize;

            // quick circle cull (center)
            const float cdx = cx - lightPos.x, cdz = cz - lightPos.z;
            if (cdx*cdx + cdz*cdz > (radius + 0.75f*tileSize)*(radius + 0.75f*tileSize))
                continue;

            float visUniform = 1.0f;
            float vis2x2[2][2]; bool useSubtile = false;

            SubtileVis2x2(vis2x2, lightPos, cx, cz, tileSize, floorHeight);
            if (vis2x2[0][0]==0 && vis2x2[0][1]==0 && vis2x2[1][0]==0 && vis2x2[1][1]==0)
                continue;
            useSubtile = true;

            // Clamp the per-tile loops to the intersected rect
            RectI drawRect = IntersectInclusive(tileRect, clipC);

            for (int y = drawRect.y0; y <= drawRect.y1; ++y)
            {
                const float texV = (y + 0.5f) / bufH;
                const float wz   = gDynamic.minZ + texV * gDynamic.sizeZ;

                for (int x = drawRect.x0; x <= drawRect.x1; ++x)
                {
                    const float texU = (x + 0.5f) / bufW;
                    const float wx   = gDynamic.minX + texU * gDynamic.sizeX;

                    const float dx = wx - lightPos.x, dz = wz - lightPos.z;
                    const float d2 = dx*dx + dz*dz;
                    if (d2 > r2) continue;

                    float u = sqrtf(d2) / radius;   // 0..1
                    if (u > 1.0f) continue;

                    // base falloff
                    float t = 1.0f - u*u;
                    float base = t*t*(3.0f - 2.0f*t);

                    // ring params (your current defaults)
                    float ringPos   = 0.0f;
                    float ringWidth = 0.2f;
                    float ringAmp   = 0.7f;

                    float du   = (u - ringPos);
                    float ring = expf(-(du*du) / (2.0f*ringWidth*ringWidth));

                    float w = base + ringAmp * ring;

                    // apply visibility (2×2)
                    float vis = visUniform;
                    if (useSubtile)
                    {
                        // IMPORTANT: sx/sy must be computed relative to the tile's full texel area,
                        // not relative to drawRect (which is clipped).
                        int sx = ((x - tileX0) * 2) / tppX; if (sx < 0) sx = 0; else if (sx > 1) sx = 1;
                        int sy = ((y - tileY0) * 2) / tppZ; if (sy < 0) sy = 0; else if (sy > 1) sy = 1;
                        vis = vis2x2[sy][sx];
                        if (vis <= 0.0f) continue;
                    }

                    w *= vis;
                    if (w <= 0.0f) continue;

                    Color& p = outBuf[y * bufW + x];
                    int r = p.r + (int)(color.r * w);
                    int g = p.g + (int)(color.g * w);
                    int b = p.b + (int)(color.b * w);
                    p.r = (unsigned char)std::min(r, 255);
                    p.g = (unsigned char)std::min(g, 255);
                    p.b = (unsigned char)std::min(b, 255);
                }
            }
        }
    }
}





// Returns 0..1 visibility from light -> tileCenter using a small perpendicular ray fan.
// spreadMeters ~ 0.15f * tileSize; numRays 3..5; epsilonFrac ~ 0.02f
static float TileVisibilityWorldRay(const Vector3& lightPos,
                                    const Vector3& tileCenter,
                                    int numRays, float spreadMeters,
                                    float originYOffset, float targetYOffset,
                                    float epsilonFrac)
{
    // Direction in XZ, build a perpendicular (for fan offsets)
    Vector3 dirXZ = { tileCenter.x - lightPos.x, 0.0f, tileCenter.z - lightPos.z };
    float len = sqrtf(dirXZ.x*dirXZ.x + dirXZ.z*dirXZ.z);
    if (len < 1e-3f) return 1.0f; // same XZ position
    Vector3 perp = { -dirXZ.z/len, 0.0f, dirXZ.x/len };

    int visible = 0;
    int rays = (numRays < 1) ? 1 : numRays;
    float half = 0.5f * (float)(rays - 1);

    Vector3 from = lightPos; from.y += originYOffset;

    for (int i = 0; i < rays; ++i) {
        float t = ((float)i - half);                 // … -2,-1,0,1,2 …
        Vector3 to = tileCenter;
        to.x += perp.x * t * spreadMeters;
        to.z += perp.z * t * spreadMeters;
        to.y  = tileCenter.y + targetYOffset;

        if (HasWorldLineOfSight(from, to, epsilonFrac, LOSMode::AI)) ++visible;  //WARNING set to AI for doors blocking light. 
        //Doors no longer bleed light. 
    }
    return (float)visible / (float)rays;
}

constexpr int LIGHT_SUBTILES = 4;

void SubtileVis4x4(
    float vis[LIGHT_SUBTILES][LIGHT_SUBTILES],
    const Vector3& lightPos,
    float cx,
    float cz,
    float tileSize,
    float floorY)
{
    for (int sy = 0; sy < LIGHT_SUBTILES; ++sy)
    {
        for (int sx = 0; sx < LIGHT_SUBTILES; ++sx)
        {
            // Produces:
            // -0.375, -0.125, +0.125, +0.375
            const float offsetX =
                ((sx + 0.5f) / LIGHT_SUBTILES - 0.5f) *
                tileSize;

            const float offsetZ =
                ((sy + 0.5f) / LIGHT_SUBTILES - 0.5f) *
                tileSize;

            const Vector3 subCenter = {
                cx + offsetX,
                floorY,
                cz + offsetZ
            };

            vis[sy][sx] =
                DDAHasLineOfSightWorld(lightPos, subCenter)
                ? 1.0f
                : 0.0f;
        }
    }
}

// --- Static bake: tile-first stamping with 4×4 sub-tile DDA LOS ---
void StampLight_Static_DDA4x4_ToBuffer(
    std::vector<Color>& outBuf,
    int bufW,
    int bufH,
    const Vector3& lightPos,
    float radius,
    Vector3 edgeColor,
    Vector3 coreColor,
    float intensity)
{
    constexpr int SUBTILES = 4;

    if (static_cast<int>(outBuf.size()) != bufW * bufH)
    {
        outBuf.assign(
            static_cast<size_t>(bufW) * bufH,
            Color{0, 0, 0, 255}
        );
    }

    const int tppX = bufW / dungeonWidth;
    const int tppZ = bufH / dungeonHeight;

    const int lx = static_cast<int>(
        floorf((lightPos.x - gDynamic.minX) / tileSize)
    );

    const int lz = static_cast<int>(
        floorf((lightPos.z - gDynamic.minZ) / tileSize)
    );

    const int R = static_cast<int>(
        ceilf(radius / tileSize)
    );

    const float radiusSquared = radius * radius;

    const int tx0 = std::max(0, lx - R);
    const int tx1 = std::min(dungeonWidth - 1, lx + R);

    const int tz0 = std::max(0, lz - R);
    const int tz1 = std::min(dungeonHeight - 1, lz + R);

    for (int tz = tz0; tz <= tz1; ++tz)
    {
        for (int tx = tx0; tx <= tx1; ++tx)
        {
            const float cx =
                gDynamic.minX + (tx + 0.5f) * tileSize;

            const float cz =
                gDynamic.minZ + (tz + 0.5f) * tileSize;

            // Quick circle cull using the tile center.
            const float centerDX = cx - lightPos.x;
            const float centerDZ = cz - lightPos.z;

            const float expandedRadius =
                radius + 0.75f * tileSize;

            if (centerDX * centerDX + centerDZ * centerDZ >
                expandedRadius * expandedRadius)
            {
                continue;
            }

            // Calculate sixteen DDA visibility samples for this tile.
            float vis4x4[SUBTILES][SUBTILES];

            SubtileVis4x4(
                vis4x4,
                lightPos,
                cx,
                cz,
                tileSize,
                floorHeight
            );

            // If every sub-tile is blocked, skip the entire tile.
            bool allBlocked = true;

            for (int sy = 0; sy < SUBTILES && allBlocked; ++sy)
            {
                for (int sx = 0; sx < SUBTILES; ++sx)
                {
                    if (vis4x4[sy][sx] > 0.0f)
                    {
                        allBlocked = false;
                        break;
                    }
                }
            }

            if (allBlocked)
            {
                continue;
            }

            // Texel bounds for this dungeon tile.
            const int x0 = tx * tppX;
            const int x1 = x0 + tppX - 1;

            const int y0 = tz * tppZ;
            const int y1 = y0 + tppZ - 1;

            for (int y = y0; y <= y1; ++y)
            {
                const float texV =
                    (y + 0.5f) / static_cast<float>(bufH);

                const float worldZ =
                    gDynamic.minZ + texV * gDynamic.sizeZ;

                for (int x = x0; x <= x1; ++x)
                {
                    const float texU =
                        (x + 0.5f) / static_cast<float>(bufW);

                    const float worldX =
                        gDynamic.minX + texU * gDynamic.sizeX;

                    const float dx = worldX - lightPos.x;
                    const float dz = worldZ - lightPos.z;

                    const float distanceSquared =
                        dx * dx + dz * dz;

                    if (distanceSquared > radiusSquared)
                    {
                        continue;
                    }

                    // Normalized distance:
                    // 0 at light center, 1 at outer radius.
                    const float u =
                        sqrtf(distanceSquared) / radius;

                    if (u > 1.0f)
                    {
                        continue;
                    }

                    // Base falloff.
                    const float t = 1.0f - u * u;

                    const float base =
                        t * t * (3.0f - 2.0f * t);

                    // Optional center glow.
                    const float ringPosition = 0.0f;
                    const float ringWidth    = 0.2f;
                    const float ringAmount   = 0.7f;

                    const float ringDistance =
                        u - ringPosition;

                    const float ring =
                        expf(
                            -(ringDistance * ringDistance) /
                            (2.0f * ringWidth * ringWidth)
                        );

                    float weight =
                        base + ringAmount * ring;

                    // Select the 4×4 visibility region containing this
                    // lightmap texel.
                    int subtileX =
                        ((x - x0) * SUBTILES) / tppX;

                    int subtileY =
                        ((y - y0) * SUBTILES) / tppZ;

                    subtileX = Clamp(
                        subtileX,
                        0,
                        SUBTILES - 1
                    );

                    subtileY = Clamp(
                        subtileY,
                        0,
                        SUBTILES - 1
                    );

                    const float visibility =
                        vis4x4[subtileY][subtileX];

                    if (visibility <= 0.0f)
                    {
                        continue;
                    }

                    weight *= visibility;

                    if (weight <= 0.0f)
                    {
                        continue;
                    }

                    // Color gradient:
                    // edgeColor at outer falloff, coreColor near center.
                    const float centerAmount =
                        1.0f - u;

                    const float corePower = 2.0f;

                    const float coreT =
                        powf(centerAmount, corePower);

                    const Vector3 mixedColor = {
                        edgeColor.x +
                            (coreColor.x - edgeColor.x) * coreT,

                        edgeColor.y +
                            (coreColor.y - edgeColor.y) * coreT,

                        edgeColor.z +
                            (coreColor.z - edgeColor.z) * coreT
                    };

                    Color& pixel =
                        outBuf[y * bufW + x];

                    const int red =
                        pixel.r +
                        static_cast<int>(
                            mixedColor.x *
                            255.0f *
                            intensity *
                            weight
                        );

                    const int green =
                        pixel.g +
                        static_cast<int>(
                            mixedColor.y *
                            255.0f *
                            intensity *
                            weight
                        );

                    const int blue =
                        pixel.b +
                        static_cast<int>(
                            mixedColor.z *
                            255.0f *
                            intensity *
                            weight
                        );

                    pixel.r = static_cast<unsigned char>(
                        std::min(red, 255)
                    );

                    pixel.g = static_cast<unsigned char>(
                        std::min(green, 255)
                    );

                    pixel.b = static_cast<unsigned char>(
                        std::min(blue, 255)
                    );

                    pixel.a = 255;
                }
            }
        }
    }
}

//--- 2×2 sub-tile visibility using your world-ray LOS fan ---
void SubtileVis2x2(float vis[2][2],
                          const Vector3& lightPos,
                          float cx, float cz, float tileSize, float floorY)
{
    // Offsets to centers of the 4 quarters: (-0.25,+0.25) * tileSize
    const float o = 0.25f * tileSize;
    const float offs[2] = {-o, +o};

    for (int sy=0; sy<2; ++sy) {
        for (int sx=0; sx<2; ++sx) {
            Vector3 subCenter = { cx + offs[sx], floorY, cz + offs[sy] };
            // reuse your TileVisibilityWorldRay(lightPos, tileCenter, numRays, spread, originY, targetY, eps)
            vis[sy][sx] = TileVisibilityWorldRay(lightPos, subCenter,
                                                 /*numRays=*/lightConfig.losNumRays,
                                                 /*spreadMeters=*/lightConfig.losSpreadFrac*tileSize,
                                                 /*originYOffset=*/lightConfig.losOriginY,
                                                 /*targetYOffset=*/lightConfig.losTargetY,
                                                 /*epsilonFrac=*/lightConfig.losEpsilonFrac);
        }
    }
}

// --- Static bake: tile-first stamping with 2×2 sub-tile LOS near occluders ---
void StampLight_StaticBase_Subtile2x2_ToBuffer(
    std::vector<Color>& outBuf,
    int bufW,
    int bufH,
    const Vector3& lightPos,
    float radius,
    Vector3 edgeColor,
    Vector3 coreColor,
    float intensity)
{
    if ((int)outBuf.size() != bufW * bufH)
    {
        outBuf.assign((size_t)bufW * bufH, Color{0, 0, 0, 255});
    }



    const int tppX = bufW / dungeonWidth;     // texels-per-tile X
    const int tppZ = bufH / dungeonHeight;    // texels-per-tile Z

    const int lx = (int)floorf((lightPos.x - gDynamic.minX) / tileSize);
    const int lz = (int)floorf((lightPos.z - gDynamic.minZ) / tileSize);
    const int R  = (int)ceilf(radius / tileSize);

    const float r2 = radius * radius;

    const int tx0 = std::max(0, lx - R);
    const int tx1 = std::min(dungeonWidth - 1, lx + R);
    const int tz0 = std::max(0, lz - R);
    const int tz1 = std::min(dungeonHeight - 1, lz + R);

    for (int tz = tz0; tz <= tz1; ++tz)
    {
        for (int tx = tx0; tx <= tx1; ++tx)
        {
            const float cx = gDynamic.minX + (tx + 0.5f) * tileSize;
            const float cz = gDynamic.minZ + (tz + 0.5f) * tileSize;

            // Quick circle cull using tile center.
            const float cdx = cx - lightPos.x;
            const float cdz = cz - lightPos.z;

            const float expandedRadius = radius + 0.75f * tileSize;
            if (cdx * cdx + cdz * cdz > expandedRadius * expandedRadius)
            {
                continue;
            }

            // Visibility.
            float visUniform = 1.0f;
            float vis2x2[2][2];
            bool useSubtile = false;

            // Compute 2×2 sub-tile visibility.
            SubtileVis2x2(vis2x2, lightPos, cx, cz, tileSize, floorHeight);

            // If all blocked, skip whole tile.
            if (vis2x2[0][0] == 0.0f &&
                vis2x2[0][1] == 0.0f &&
                vis2x2[1][0] == 0.0f &&
                vis2x2[1][1] == 0.0f)
            {
                continue;
            }

            useSubtile = true;

            // Texel bounds for this tile.
            const int x0 = tx * tppX;
            const int x1 = x0 + tppX - 1;
            const int y0 = tz * tppZ;
            const int y1 = y0 + tppZ - 1;

            for (int y = y0; y <= y1; ++y)
            {
                const float texV = (y + 0.5f) / (float)bufH;
                const float wz   = gDynamic.minZ + texV * gDynamic.sizeZ;

                for (int x = x0; x <= x1; ++x)
                {
                    const float texU = (x + 0.5f) / (float)bufW;
                    const float wx   = gDynamic.minX + texU * gDynamic.sizeX;

                    const float dx = wx - lightPos.x;
                    const float dz = wz - lightPos.z;
                    const float d2 = dx * dx + dz * dz;

                    if (d2 > r2)
                    {
                        continue;
                    }

                    // u = 0 at light center, 1 at outer radius.
                    float u = sqrtf(d2) / radius;
                    if (u > 1.0f)
                    {
                        continue;
                    }

                    // Base falloff.
                    float t = 1.0f - u * u;
                    float base = t * t * (3.0f - 2.0f * t);

                    // Optional center boost/ring.
                    // With ringPos = 0.0, this is really a center glow,
                    // not an outer ring.
                    float ringPos   = 0.0f;
                    float ringWidth = 0.2f;
                    float ringAmp   = 0.7f;

                    float du   = u - ringPos;
                    float ring = expf(-(du * du) / (2.0f * ringWidth * ringWidth));

                    float w = base + ringAmp * ring;

                    // Apply visibility.
                    float vis = visUniform;

                    if (useSubtile)
                    {
                        int sx = ((x - x0) * 2) / tppX;
                        if (sx < 0) sx = 0;
                        else if (sx > 1) sx = 1;

                        int sy = ((y - y0) * 2) / tppZ;
                        if (sy < 0) sy = 0;
                        else if (sy > 1) sy = 1;

                        vis = vis2x2[sy][sx];

                        if (vis <= 0.0f)
                        {
                            continue;
                        }
                    }

                    w *= vis;

                    if (w <= 0.0f)
                    {
                        continue;
                    }

                    // ----------------------------------------------------
                    // Color gradient:
                    // edgeColor at outer falloff, coreColor near center.
                    // ----------------------------------------------------

                    float centerAmount = 1.0f - u;

                    float corePower = 2.0f; // lower = wider orange, higher = tighter orange
                    float coreT = powf(centerAmount, corePower);

                    Vector3 mixedColor = {
                        edgeColor.x + (coreColor.x - edgeColor.x) * coreT,
                        edgeColor.y + (coreColor.y - edgeColor.y) * coreT,
                        edgeColor.z + (coreColor.z - edgeColor.z) * coreT
                    };

                    Color& p = outBuf[y * bufW + x];

                    int r = p.r + (int)(mixedColor.x * 255.0f * intensity * w);
                    int g = p.g + (int)(mixedColor.y * 255.0f * intensity * w);
                    int b = p.b + (int)(mixedColor.z * 255.0f * intensity * w);

                    p.r = (unsigned char)std::min(r, 255);
                    p.g = (unsigned char)std::min(g, 255);
                    p.b = (unsigned char)std::min(b, 255);
                    p.a = 255;
                }
            }
        }
    }
}


// Compute world-space bounds from dungeon indices & tile size.
static void ComputeDungeonXZBounds(int dungeonWidth, int dungeonHeight, float tileSize,
                                   float baseY, float& outMinX, float& outMinZ,
                                   float& outSizeX, float& outSizeZ)
{
    Vector3 p00 = GetDungeonWorldPos(0, 0, dungeonWidth > 0 ? tileSize : 1.0f, baseY);
    Vector3 p11 = GetDungeonWorldPos(dungeonWidth - 1, dungeonHeight - 1, tileSize, baseY);

    float half = tileSize * 0.5f;

    float minX = std::min(p00.x, p11.x) - half;
    float maxX = std::max(p00.x, p11.x) + half;
    float minZ = std::min(p00.z, p11.z) - half;
    float maxZ = std::max(p00.z, p11.z) + half;

    outMinX = minX;
    outMinZ = minZ;
    outSizeX = (maxX - minX);
    outSizeZ = (maxZ - minZ);
}

void InitWallDynamicLightmap(int res)
{
    gStaticBase.clear();
    // If re-initting, free the old GPU texture to avoid leaks
    if (gWallDynamic.tex.id != 0){
        UnloadTexture(gWallDynamic.tex);
    } 

    // Resolution
    gWallDynamic.w = res;
    gWallDynamic.h = res;

    gStaticBase.assign((size_t)gWallDynamic.w * gWallDynamic.h, (Color){0,0,0,255});

    // World-space mapping for this level (XZ bounds)
    ComputeDungeonXZBounds(dungeonWidth, dungeonHeight, tileSize, floorHeight,
                           gWallDynamic.minX, gWallDynamic.minZ, gWallDynamic.sizeX, gWallDynamic.sizeZ);

    // CPU buffer (black = no light)
    gWallDynamic.pixels.assign(gWallDynamic.w * gWallDynamic.h, (Color){0,0,0,255});

    // GPU texture
    Image img = GenImageColor(gWallDynamic.w, gWallDynamic.h, BLACK);
    ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8); // <- ensure RGBA8
    gWallDynamic.tex = LoadTextureFromImage(img);
    UnloadImage(img);

    SetTextureFilter(gWallDynamic.tex, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(gWallDynamic.tex, TEXTURE_WRAP_CLAMP);

    TraceLog(LOG_INFO, "InitDynamicLightmap: w=%d h=%d tile=%.1f floorY=%.1f",
         dungeonWidth, dungeonHeight, tileSize, floorHeight);

    TraceLog(LOG_INFO, "Bounds: minX=%.1f minZ=%.1f sizeX=%.1f sizeZ=%.1f",
         gWallDynamic.minX, gWallDynamic.minZ, gWallDynamic.sizeX, gWallDynamic.sizeZ);
}



void InitDynamicLightmap(int res)
{
    gStaticBase.clear();
    // If re-initting, free the old GPU texture to avoid leaks
    if (gDynamic.tex.id != 0){
        UnloadTexture(gDynamic.tex);
    } 

    // Resolution
    gDynamic.w = res;
    gDynamic.h = res;

    gStaticBase.assign((size_t)gDynamic.w * gDynamic.h, (Color){0,0,0,255});

    // World-space mapping for this level (XZ bounds)
    ComputeDungeonXZBounds(dungeonWidth, dungeonHeight, tileSize, floorHeight,
                           gDynamic.minX, gDynamic.minZ, gDynamic.sizeX, gDynamic.sizeZ);

    // CPU buffer (black = no light)
    gDynamic.pixels.assign(gDynamic.w * gDynamic.h, (Color){0,0,0,255});

    // GPU texture
    Image img = GenImageColor(gDynamic.w, gDynamic.h, BLACK);
    ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8); // <- ensure RGBA8
    gDynamic.tex = LoadTextureFromImage(img);
    UnloadImage(img);

    SetTextureFilter(gDynamic.tex, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(gDynamic.tex, TEXTURE_WRAP_CLAMP);

    TraceLog(LOG_INFO, "InitDynamicLightmap: w=%d h=%d tile=%.1f floorY=%.1f",
         dungeonWidth, dungeonHeight, tileSize, floorHeight);

    TraceLog(LOG_INFO, "Bounds: minX=%.1f minZ=%.1f sizeX=%.1f sizeZ=%.1f",
         gDynamic.minX, gDynamic.minZ, gDynamic.sizeX, gDynamic.sizeZ);
}

std::vector<int> GetStaticLightIndices(const Vector3& doorPos)
{
    std::vector<int> affected;

    for (int i = 0; i < (int)dungeonLights.size(); ++i)
    {
        const LightSource& l = dungeonLights[i];

        float dist = Vector3Distance(doorPos, l.position);
        if (dist < l.range)
        {
            affected.push_back(i);
        }
    }

    return affected;
}



// Simple smooth falloff (1 at center -> 0 at radius)
float SmoothFalloff(float d, float radius)
{
    if (d >= radius) return 0.0f;
    float t = 1.0f - (d / radius);   // 1..0
    // smootherstep style
    return t * t * (3.0f - 2.0f * t);
}


XZBounds ComputeXZFromTiles(const std::vector<FloorTile>& tiles, float tileSize) {
    XZBounds b{ FLT_MAX, -FLT_MAX, +FLT_MAX, -FLT_MAX };
    for (const auto& t : tiles) {
        b.minX = std::min(b.minX, t.position.x);
        b.maxX = std::max(b.maxX, t.position.x);
        b.minZ = std::min(b.minZ, t.position.z);
        b.maxZ = std::max(b.maxZ, t.position.z);
    }
    const float half = tileSize * 0.5f;
    b.minX -= half; b.maxX += half;
    b.minZ -= half; b.maxZ += half;
    return b;


}

void DilateLightIntoWalls(
    std::vector<Color>& buffer,
    int width,
    int height,
    int passes,
    float dilationStrength)
{
    if (static_cast<int>(buffer.size()) != width * height)
        return;

    dilationStrength = Clamp(
        dilationStrength,
        0.0f,
        1.0f
    );

    const std::vector<Color> original = buffer;
    std::vector<Color> source;

    for (int pass = 0; pass < passes; ++pass)
    {
        source = buffer;

        for (int y = 1; y < height - 1; ++y)
        {
            for (int x = 1; x < width - 1; ++x)
            {
                if (!IsWallLightmapTexel(x, y, width, height))
                    continue;

                Color maxNeighbor = source[y * width + x];

                const Color neighbors[] = {
                    source[y * width + x - 1],
                    source[y * width + x + 1],
                    source[(y - 1) * width + x],
                    source[(y + 1) * width + x]
                };

                for (const Color& neighbor : neighbors)
                {
                    maxNeighbor.r =
                        std::max(maxNeighbor.r, neighbor.r);

                    maxNeighbor.g =
                        std::max(maxNeighbor.g, neighbor.g);

                    maxNeighbor.b =
                        std::max(maxNeighbor.b, neighbor.b);
                }

                Color& destination = buffer[y * width + x];

                destination.r = static_cast<unsigned char>(
                    destination.r +
                    (maxNeighbor.r - destination.r) *
                    dilationStrength
                );

                destination.g = static_cast<unsigned char>(
                    destination.g +
                    (maxNeighbor.g - destination.g) *
                    dilationStrength
                );

                destination.b = static_cast<unsigned char>(
                    destination.b +
                    (maxNeighbor.b - destination.b) *
                    dilationStrength
                );

                destination.a = 255;
            }
        }
    }

    // Absolute guarantee that logical floor texels remain unchanged.
    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            if (!IsWallLightmapTexel(x, y, width, height))
            {
                buffer[y * width + x] =
                    original[y * width + x];
            }
        }
    }
}



static void StampDynamicLight(const Vector3& lightPos, float radius, Color color) {
    // Map world XZ -> texture space //used for fireballs and player light, No occlusion
    float u = (lightPos.x - gDynamic.minX) / gDynamic.sizeX; // 0..1
    float v = (lightPos.z - gDynamic.minZ) / gDynamic.sizeZ; // 0..1

    int cx = (int)(u * gDynamic.w);
    int cy = (int)(v * gDynamic.h);

    int rx = (int)ceilf((radius / gDynamic.sizeX) * gDynamic.w);
    int ry = (int)ceilf((radius / gDynamic.sizeZ) * gDynamic.h);

    int x0 = std::max(0, cx - rx), x1 = std::min(gDynamic.w - 1, cx + rx);
    int y0 = std::max(0, cy - ry), y1 = std::min(gDynamic.h - 1, cy + ry);

    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            float texU = (x + 0.5f) / gDynamic.w;
            float texV = (y + 0.5f) / gDynamic.h;
            float wx = gDynamic.minX + texU * gDynamic.sizeX;
            float wz = gDynamic.minZ + texV * gDynamic.sizeZ;

            float dx = wx - lightPos.x;
            float dz = wz - lightPos.z;
            float d  = sqrtf(dx*dx + dz*dz);

            float w = SmoothFalloff(d, radius);
            if (w <= 0.0f) continue;

            Color& p = gDynamic.pixels[y * gDynamic.w + x];

            // Additive (clamped); dynamic map stores 0..255 color
            int r = p.r + (int)(color.r * w);
            int g = p.g + (int)(color.g * w);
            int b = p.b + (int)(color.b * w);
            p.r = (unsigned char)std::min(r, 255);
            p.g = (unsigned char)std::min(g, 255);
            p.b = (unsigned char)std::min(b, 255);
            // alpha unused; keep 255
        }
    }
}

void BuildStaticLightmapOnce(
    const std::vector<LightSource>& dungeonLights)
{
    gStaticBase.assign(
        static_cast<size_t>(gDynamic.w) * gDynamic.h,
        Color{0, 0, 0, 255}
    );

    const size_t totalLights = dungeonLights.size();

    for (size_t i = 0; i < totalLights; ++i)
    {
        const LightSource& L = dungeonLights[i];

        if (GameSettings::useDDALighting){
            // FOR FAST LIGHT LOADS, ENABLE THIS.  
            StampLight_Static_DDA4x4_ToBuffer(
                gStaticBase,
                gDynamic.w,
                gDynamic.h,
                L.position,
                L.range,
                L.edgeColor,
                L.coreColor,
                L.intensity
            );

        }else{
            StampLight_StaticBase_Subtile2x2_ToBuffer(
                gStaticBase,
                gDynamic.w,
                gDynamic.h,
                L.position,
                L.range,
                L.edgeColor,
                L.coreColor,
                L.intensity
            );

        }

        // Updating the screen after every light may add unnecessary overhead.
        if (i % 5 == 0 || i + 1 == totalLights)
        {
            const float lightProgress =
                static_cast<float>(i + 1) /
                static_cast<float>(totalLights);

            UpdateLoadingScreen(
                lightProgress,
                TextFormat(
                    "Baking Static Lights... %d / %d",
                    static_cast<int>(i + 1),
                    static_cast<int>(totalLights)
                )
            );
        }
    }

    if (GameSettings::useDDALighting){
            // Run once after every light has been baked.
            // Preserve the accurate, non-bleeding DDA result for floors.
            gStaticWallBase = gStaticBase;

            // Only the wall version gets dilation.
            DilateLightIntoWalls(
                gStaticWallBase,
                gWallDynamic.tex.width,
                gWallDynamic.tex.height,
                3,
                0.9f
            );

    }

}


void BuildDynamicLightmapFromFrameLights(const std::vector<LightSample>& frameLights)
{
    // Start from the static base. Copy the static light values every frame.
    gDynamic.pixels = gStaticBase;
    gWallDynamic.pixels = gStaticWallBase;

    //skip the player light for now. looks bad when getting close to static lights, makes it too orange.

    //Dynamic player light
    const LightSample ls =  {
        player.position,
        Vector3{1.0, 0.6, 0.3}, 
        600.0f, //hard coded, lightConfig.playerRadius doesn't work?
        lightConfig.playerIntensity,
    };

    Color c = {
        (unsigned char)Clamp(ls.color.x * 255.0f * ls.intensity, 0.0f, 255.0f),
        (unsigned char)Clamp(ls.color.y * 255.0f * ls.intensity, 0.0f, 255.0f),
        (unsigned char)Clamp(ls.color.z * 255.0f * ls.intensity, 0.0f, 255.0f),
        255
    };



    //stamp player light. 
    StampDynamicLight(ls.pos, ls.range, c);  

    // Stamp dynamic movers (fireballs).
    for (const LightSample& L : frameLights) {
        
        Color c = {
            (unsigned char)Clamp(L.color.x * 255.0f * L.intensity, 0.0f, 255.0f),
            (unsigned char)Clamp(L.color.y * 255.0f * L.intensity, 0.0f, 255.0f),
            (unsigned char)Clamp(L.color.z * 255.0f * L.intensity, 0.0f, 255.0f),
            255
        };

        if (L.intensity <= 0.0f) continue;

        StampDynamicLight(L.pos, L.range, c);
        // No occlusion for fireballs, too expensive. 
    }

    UpdateTexture(gDynamic.tex, gDynamic.pixels.data());

    UpdateTexture(gWallDynamic.tex, gWallDynamic.pixels.data());

}




