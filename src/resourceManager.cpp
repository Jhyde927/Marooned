
#include "resourceManager.h"
#include "world.h"
#include "lighting.h"
#include "terrainChunking.h"
#include "rlgl.h"
#include "utilities.h"
#include "camera_system.h"
#include "shaderSetup.h"
#include "game_settings.h"
#include <filesystem>

ResourceManager* ResourceManager::_instance = nullptr;

void ResourceManager::ensureFallback_() const {
    if (_fallbackReady) return;
    Image img = GenImageChecked(64, 64, 8, 8, MAGENTA, BLACK);
    _fallbackTex = LoadTextureFromImage(img);

    UnloadImage(img);
    if (_fallbackTex.id == 0) {
        Image tiny = GenImageColor(1, 1, WHITE);
        _fallbackTex = LoadTextureFromImage(tiny);
        UnloadImage(tiny);
    }
    _fallbackReady = (_fallbackTex.id != 0);
}

ResourceManager& ResourceManager::Get() {
    if (!_instance) _instance = new ResourceManager();
    return *_instance;
}

// Texture
Texture2D& ResourceManager::LoadTexture(const std::string& name, const std::string& path) {
    auto it = _textures.find(name);
    if (it != _textures.end()) return it->second;

    if (path.empty()) {
        TraceLog(LOG_ERROR, "❌ LoadTexture failed: empty path for texture '%s'", name.c_str());
        ensureFallback_();
        return _fallbackTex;
    }

    Texture2D tex = ::LoadTexture(path.c_str());

    if (!IsTextureValid(tex)) {
        TraceLog(LOG_ERROR, "❌ LoadTexture failed for '%s' at path '%s'", name.c_str(), path.c_str());
        ensureFallback_();
        return _fallbackTex;
    }

    _textures.emplace(name, tex);
    return _textures[name];
}

Texture2D& ResourceManager::GetTexture(const std::string& name) {
    auto it = _textures.find(name);
    if (it != _textures.end()) return it->second;

    ensureFallback_();
    TraceLog(LOG_ERROR, "Missing texture: %s (using fallback)", name.c_str());
    return _fallbackTex; // safe: owned member, not a temporary
}

// Model
Model& ResourceManager::LoadModel(const std::string& name,
                                 const std::string& path)
{
    auto it = _models.find(name);
    if (it != _models.end()) {
        return it->second;
    }

    Model m = ::LoadModel(path.c_str());

    if (!IsModelValid(m)) {
        TraceLog(LOG_ERROR,
                 "LoadModel failed for '%s' at path '%s'; using fallback cube",
                 name.c_str(), path.c_str());

        UnloadModel(m);
        m = LoadModelFromMesh(GenMeshCube(1.0f, 1.0f, 1.0f));

        ensureFallback_();

        m.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = _fallbackTex;
    }

    auto result = _models.emplace(name, m);
    return result.first->second;
}

Model& ResourceManager::AddModelFromMesh(const std::string& name, Mesh mesh)   // note: Mesh by value is fine
{
    auto it = _models.find(name);
    if (it != _models.end()) return it->second;

    // Construct directly in the map (no intermediate copy)
    auto [insertIt, inserted] = _models.emplace(name, ::LoadModelFromMesh(mesh));
    return insertIt->second;
}

void ResourceManager::ensureFallbackModel_() const
{
    if (_fallbackModel.meshCount == 0) {
        _fallbackModel = LoadModelFromMesh(
            GenMeshCube(1.0f, 1.0f, 1.0f)
        );

        ensureFallback_();

        _fallbackModel.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture =
            _fallbackTex;

    }
}

Model& ResourceManager::GetModel(const std::string& name)
{
    auto it = _models.find(name);
    if (it != _models.end()) {
        return it->second;
    }

    ensureFallbackModel_();
    TraceLog(LOG_ERROR, "Missing model: %s (using fallback)", name.c_str());
    return _fallbackModel;
}

const Model& ResourceManager::GetModel(const std::string& name) const
{
    auto it = _models.find(name);
    if (it != _models.end()) {
        return it->second;
    }

    ensureFallbackModel_();
    TraceLog(LOG_ERROR, "Missing model: %s (using fallback)", name.c_str());
    return _fallbackModel;
}

// Shader
Shader& ResourceManager::LoadShader(const std::string& name,
                                    const std::string& vsPath,
                                    const std::string& fsPath)
{
    auto it = _shaders.find(name);
    if (it != _shaders.end()) {
        return it->second;
    }

    Shader s{};

    bool missingVertex = !vsPath.empty() && !FileExists(vsPath.c_str());
    bool missingFragment = !fsPath.empty() && !FileExists(fsPath.c_str());

    if (missingVertex || missingFragment) {
        TraceLog(LOG_ERROR,
                 "Missing shader file for '%s': VS='%s', FS='%s'",
                 name.c_str(), vsPath.c_str(), fsPath.c_str());

        s = { rlGetShaderIdDefault(), rlGetShaderLocsDefault() };
    } else {
        s = ::LoadShader(
            vsPath.empty() ? nullptr : vsPath.c_str(),
            fsPath.empty() ? nullptr : fsPath.c_str()
        );

        if (!IsShaderValid(s)) {
            TraceLog(LOG_ERROR,
                     "Shader '%s' failed to load; using default",
                     name.c_str());

            UnloadShader(s);
            s = { rlGetShaderIdDefault(), rlGetShaderLocsDefault() };
        }
    }

    auto result = _shaders.emplace(name, s);
    return result.first->second;
}

Shader& ResourceManager::GetShader(const std::string& name) const
{
    auto it = _shaders.find(name);
    if (it != _shaders.end()) {
        return const_cast<Shader&>(it->second);
    }

    TraceLog(LOG_ERROR,
             "Missing shader: %s (using default)", name.c_str());

    _fallbackShader = {
        rlGetShaderIdDefault(),
        rlGetShaderLocsDefault()
    };

    return _fallbackShader;
}

// RenderTexture
RenderTexture2D& ResourceManager::LoadRenderTexture(const std::string& name, int w, int h)
{
    auto it = _renderTextures.find(name);
    if (it != _renderTextures.end())
    {
        // If you want: validate size here, or just return existing.
        return *it->second;
    }

    RenderTexture2D rt = ::LoadRenderTexture(w, h);
    auto ptr = std::make_unique<RenderTexture2D>(rt);

    auto [insertIt, ok] = _renderTextures.emplace(name, std::move(ptr));
    return *insertIt->second;
}

RenderTexture2D& ResourceManager::GetRenderTexture(const std::string& name)
{
    auto it = _renderTextures.find(name);
    if (it == _renderTextures.end())
        throw std::runtime_error("RenderTexture not found: " + name);

    return *it->second;
}

    const RenderTexture2D& ResourceManager::GetRenderTexture(const std::string& name) const
    {
        auto it = _renderTextures.find(name);
        if (it == _renderTextures.end())
            throw std::runtime_error("RenderTexture not found: " + name);

        return *it->second;
    }


Font& ResourceManager::LoadFont(const std::string& name,const std::string& path, int baseSize, int filter)
{
    auto it = _fonts.find(name);
    if (it != _fonts.end()) return it->second;

    // Load with control over bake size (crisp at large sizes)
    Font f = LoadFontEx(path.c_str(), baseSize, nullptr, 0);

    // Optional safety: fall back to default font if something failed
    if (f.texture.id == 0) {
        TraceLog(LOG_WARNING, "LoadFontEx failed for %s, using default font.", path.c_str());
        f = GetFontDefault();
    } else {
        // Choose smoothing/pixel look
        SetTextureFilter(f.texture, filter);
    }

    _fonts.emplace(name, f);
    return _fonts[name];
}

Font& ResourceManager::GetFont(const std::string& name)
{
    auto it = _fonts.find(name);
    if (it == _fonts.end()) {
        TraceLog(LOG_WARNING, "GetFont: '%s' not found, returning default font.", name.c_str());
        static Font fallback = GetFontDefault(); // static to keep ref valid
        return fallback;
    }
    return it->second;
}

void ResourceManager::UnloadAllFonts()
{
    for (auto& [_, font] : _fonts) {
        UnloadFont(font);
    }
    _fonts.clear();
}

// Loads all resources automatically from set directories and automatically assigns
// identifiers to the stem of the file (assets/sprites/mysprite.png -> mysprite).
// - Fonts from assets/fonts/
// - Sprites from assets/sprites/
// - Models from assets/Models/
// - Shaders from assets/shaders/
// It automatically groups vertex and fragment shaders together.
void ResourceManager::LoadAllResources() {
    //render textures
    RenderTexture& scene = R.LoadRenderTexture("sceneTexture", GetScreenWidth(), GetScreenHeight());
    SetTextureFilter(scene.texture, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(scene.texture, TEXTURE_WRAP_CLAMP);
    SetTextureWrap(scene.texture, TEXTURE_WRAP_CLAMP);
    //SetTextureWrap(R.GetRenderTexture("postProcessTexture").texture, TEXTURE_WRAP_CLAMP);

    // All fonts are passed base 128 and TEXTURE_FILTER_BILINEAR by default, but if ever
    // needed then create a set with the stems and assign variable arguments that way.
    // For some reason this approach throws some warnings. Weird, nothing should have changed.
    for (const auto &file: std::filesystem::recursive_directory_iterator("assets/fonts/")) {
        if (file.is_regular_file()) {
            LoadFont(file.path().stem().string(), file.path().string());
        }
    }

    // Load all sprites
    for (const auto &file: std::filesystem::recursive_directory_iterator("assets/sprites/")) {
        if (file.is_regular_file()) {
            LoadTexture(file.path().stem().string(), file.path().string());
        }
    }

    // Load all models
    for (const auto &file: std::filesystem::recursive_directory_iterator("assets/Models/")) {
        if (file.is_regular_file()) {
            LoadModel(file.path().stem().string(), file.path().string());
        }
    }
    R.LoadModel("palmTreeInstanced", "assets/Models/palmTree.glb");
    R.AddModelFromMesh("squareBolt", GenMeshCube(2.0f, 2.0f, 20.0f));
    R.AddModelFromMesh("skyModel", GenMeshCube(1.0f, 1.0f, 1.0f));
    R.AddModelFromMesh("waterModel", GenMeshCylinder(16000.0f, 1.0f, 128));
    R.AddModelFromMesh("ceilingPlane", GenMeshPlane(1.0f, 1.0f, 1, 1)); //we can scale it later. 
    R.AddModelFromMesh("shadowQuad",GenMeshPlane(1.0f, 1.0f, 1, 1)); //still used for enemy shadows

    // Load all shaders
    for (const auto &file: std::filesystem::recursive_directory_iterator("assets/shaders/")) {
        if (!file.is_regular_file()) {
            continue;
        }

        std::string filename = file.path().stem().string();
        if (_shaders.find(filename) != _shaders.end()) {
            continue;
        }

        if (file.path().extension().string() == ".fs") {
            std::filesystem::path vertex = file.path().parent_path() / (filename + ".vs");
            LoadShader(filename, (std::filesystem::exists(vertex) ? vertex.string() : ""), file.path().string());
        }
        else if (file.path().extension().string() == ".vs") {
            std::filesystem::path frag = file.path().parent_path() / (filename + ".fs");
            LoadShader(filename, file.path().string(), (std::filesystem::exists(frag) ? frag.string() : ""));
        }
    }
}

void ResourceManager::SetShaderValues(){

    ShaderSetup::InitGhostShader(ShaderSetup::gGhost);
    ShaderSetup::InitAlphaCutout(ShaderSetup::gAlpha);
    ShaderSetup::InitShadowShader(ShaderSetup::gShadow);
    ShaderSetup::InitWeaponOutlineFx();
    ShaderSetup::InitJournalShader();

}

void ResourceManager::SetTerrainShaderValues(){ 
    // Load textures (tileable, power-of-two helps mips)
    Shader& terrainShader = R.GetShader("terrainShader");

    Shader& sh = R.GetShader("terrainShader");
    //
    Vector3 oceanColor = MakeTerrainWaterColor(ShaderSetup::GetCurrentSkyTopFogColor());//{0.25, 0.73, 1.0};

    int waterColorLoc = GetShaderLocation(sh, "u_waterColor");
    SetShaderValue(sh, waterColorLoc, &oceanColor, SHADER_UNIFORM_VEC3);

    sh.locs[SHADER_LOC_MAP_ALBEDO]    = GetShaderLocation(sh, "texGrass");
    sh.locs[SHADER_LOC_MAP_METALNESS] = GetShaderLocation(sh, "texSand");
    sh.locs[SHADER_LOC_MAP_OCCLUSION] = GetShaderLocation(sh, "textureOcclusion");

    Texture2D grass = R.GetTexture("grassTexture");
    Texture2D sand  = R.GetTexture("sandTexture");

    GenTextureMipmaps(&grass);
    GenTextureMipmaps(&sand);

    SetTextureFilter(grass, TEXTURE_FILTER_TRILINEAR);
    SetTextureFilter(sand,  TEXTURE_FILTER_TRILINEAR);

    SetTextureWrap(grass, TEXTURE_WRAP_REPEAT);
    SetTextureWrap(sand,  TEXTURE_WRAP_REPEAT);

    for (auto& c : terrain.chunks) {
        if (c.model.materialCount == 0) continue;
        Material& m = c.model.materials[0];
        m.shader = sh;
        SetMaterialTexture(&m, MATERIAL_MAP_ALBEDO,    grass);
        SetMaterialTexture(&m, MATERIAL_MAP_METALNESS, sand);
        SetMaterialTexture(&m, MATERIAL_MAP_OCCLUSION, gTreeShadowMask.rt.texture);
    }

    // world extents (whole island)
    Vector2 minXZ = { -terrainScale.x*0.5f, -terrainScale.z*0.5f };
    Vector2 sizeXZ= {  terrainScale.x,        terrainScale.z      };
    SetShaderValue(sh, GetShaderLocation(sh,"u_WorldMinXZ"),  &minXZ,  SHADER_UNIFORM_VEC2);
    SetShaderValue(sh, GetShaderLocation(sh,"u_WorldSizeXZ"), &sizeXZ, SHADER_UNIFORM_VEC2);

    // tiling (start simple)
    float grassTiles=60.0f, sandTiles=20.0f;
    SetShaderValue(sh, GetShaderLocation(sh,"grassTiling"), &grassTiles, SHADER_UNIFORM_FLOAT);
    SetShaderValue(sh, GetShaderLocation(sh,"sandTiling"),  &sandTiles,  SHADER_UNIFORM_FLOAT);
    
    // sampler → unit
    int u2=2;

    int locOcc   = GetShaderLocation(terrainShader, "textureOcclusion");

    SetShaderValue(terrainShader, locOcc,   &u2, SHADER_UNIFORM_INT);


    SetShaderValueTexture(terrainShader, locOcc,   gTreeShadowMask.rt.texture); // unit 2

    // --- World bounds and tiling
    int locWorldMinXZ  = GetShaderLocation(terrainShader, "u_WorldMinXZ");
    int locWorldSizeXZ = GetShaderLocation(terrainShader, "u_WorldSizeXZ");
    // int locGrassTile   = GetShaderLocation(terrainShader, "grassTiling");
    // int locSandTile    = GetShaderLocation(terrainShader, "sandTiling");

    Vector2 t_worldMinXZ  = { -terrainScale.x * 0.5f, -terrainScale.z * 0.5f };
    Vector2 t_worldSizeXZ = {  terrainScale.x,          terrainScale.z       };
    SetShaderValue(terrainShader, locWorldMinXZ,  &t_worldMinXZ,  SHADER_UNIFORM_VEC2);
    SetShaderValue(terrainShader, locWorldSizeXZ, &t_worldSizeXZ, SHADER_UNIFORM_VEC2);


    // --- Fog and sky
    Vector3 skyTop  = ShaderSetup::GetCurrentSkyTopFogColor();
    Vector3 skyHorz = ShaderSetup::GetCurrentSkyFogColor();//{0.60f, 0.80f, 0.95f};
    float fogStart  = 1000.0f; //fog start set every frame in update shaders
    float fogEnd    = GameSettings::terrainFogEnd;
    float seaLevel  = 400.0f;
    float falloff   = 0.002f;

    SetShaderValue(terrainShader, GetShaderLocation(terrainShader, "u_SkyColorTop"),      &skyTop,   SHADER_UNIFORM_VEC3);
    SetShaderValue(terrainShader, GetShaderLocation(terrainShader, "u_SkyColorHorizon"),  &skyHorz,  SHADER_UNIFORM_VEC3);
    SetShaderValue(terrainShader, GetShaderLocation(terrainShader, "u_FogStart"),         &fogStart, SHADER_UNIFORM_FLOAT);
    SetShaderValue(terrainShader, GetShaderLocation(terrainShader, "u_FogEnd"),           &fogEnd,   SHADER_UNIFORM_FLOAT);
    SetShaderValue(terrainShader, GetShaderLocation(terrainShader, "u_SeaLevel"),         &seaLevel, SHADER_UNIFORM_FLOAT);
    SetShaderValue(terrainShader, GetShaderLocation(terrainShader, "u_FogHeightFalloff"), &falloff,  SHADER_UNIFORM_FLOAT);

}




void ResourceManager::SetLightingShaderValues()
{
    Shader& lightingShader = R.GetShader("lightingShader");
    ShaderSetup::InitCeilingShader(ShaderSetup::gCeiling);

    // Tell raylib about emission sampler location (you use texture4)
    lightingShader.locs[SHADER_LOC_MAP_EMISSION] =
        GetShaderLocation(lightingShader, "texture4");

    // Assign lighting shader to all dungeon models (except ceiling)
    // Model& floorModel    = R.GetModel("floorTileGray");
    // Model& wallModel     = R.GetModel("wallSegment");
    Model& windowModel   = R.GetModel("windowWay");
    Model& doorwayModel  = R.GetModel("doorWayGray");
    Model& launcherModel = R.GetModel("stonePillar");
    Model& barrelModel   = R.GetModel("barrelModel");
    Model& brokeModel    = R.GetModel("brokeBarrel");
    Model& boxModel      = R.GetModel("box");
    Model& woodFloor     = R.GetModel("woodFloor");
    Model& woodWall      = R.GetModel("woodWall");
    Model& woodDoorWay   = R.GetModel("woodDoorWay");
    Model& woodWallHalf  = R.GetModel("woodWallHalf");
    Model& tableSet      = R.GetModel("TableSet");
    Model& cratePile     = R.GetModel("cratePile");
    Model& stool         = R.GetModel("stool");
    Model& bonePile      = R.GetModel("bonePile");
    Model& candelabra    = R.GetModel("candelabra");
    Model& cannonballs   = R.GetModel("cannonBalls");
    Model& shopDoor      = R.GetModel("shopDoorWay");
    Model& lampModel     = R.GetModel("lampModel");

    //apply texture to cratePile. Find a better place for this. 
    Texture2D crateTex = R.GetTexture("cratePile");
    for (int i = 0; i < cratePile.materialCount; i++)
    {
        cratePile.materials[i].maps[MATERIAL_MAP_DIFFUSE].texture = crateTex;
    }

    //for (int i = 0; i < wallModel.materialCount;    ++i) wallModel.materials[i].shader    = lightingShader;
    for (int i = 0; i < windowModel.materialCount;  ++i) windowModel.materials[i].shader  = lightingShader;
    for (int i = 0; i < doorwayModel.materialCount; ++i) doorwayModel.materials[i].shader = lightingShader;
    for (int i = 0; i < launcherModel.materialCount;++i) launcherModel.materials[i].shader= lightingShader;
    for (int i = 0; i < barrelModel.materialCount;  ++i) barrelModel.materials[i].shader  = lightingShader;
    for (int i = 0; i < brokeModel.materialCount;   ++i) brokeModel.materials[i].shader   = lightingShader;
    for (int i = 0; i < boxModel.materialCount;   ++i) boxModel.materials[i].shader   = lightingShader;
    for (int i = 0; i < woodFloor.materialCount;   ++i) woodFloor.materials[i].shader   = lightingShader;
    for (int i = 0; i < woodWall.materialCount;   ++i) woodWall.materials[i].shader   = lightingShader;
    for (int i = 0; i < woodWallHalf.materialCount;   ++i) woodWallHalf.materials[i].shader   = lightingShader;
    for (int i = 0; i < woodDoorWay.materialCount;   ++i) woodDoorWay.materials[i].shader   = lightingShader;
    for (int i = 0; i < tableSet.materialCount;   ++i) tableSet.materials[i].shader   = lightingShader;
    for (int i = 0; i < cratePile.materialCount;   ++i) cratePile.materials[i].shader   = lightingShader;
    for (int i = 0; i < stool.materialCount;   ++i) stool.materials[i].shader   = lightingShader;
    for (int i = 0; i < bonePile.materialCount;   ++i) bonePile.materials[i].shader   = lightingShader;
    for (int i = 0; i < candelabra.materialCount;   ++i) candelabra.materials[i].shader   = lightingShader;
    for (int i = 0; i < cannonballs.materialCount;   ++i) cannonballs.materials[i].shader   = lightingShader;
    for (int i = 0; i < shopDoor.materialCount;   ++i) shopDoor.materials[i].shader   = lightingShader;
    for (int i = 0; i < lampModel.materialCount;   ++i) lampModel.materials[i].shader   = lightingShader;

    // Bind the lightmap texture to EMISSION slot for each model material
    auto setLightmap = [&](Model& m){
        for (int i = 0; i < m.materialCount; ++i){
            m.materials[i].maps[MATERIAL_MAP_EMISSION].texture = gDynamic.tex;
        }
    };

    if (GameSettings::useDDALighting){
        for (int i = 0; i < doorwayModel.materialCount; ++i){ //doorways use gWallDynamic.tex where light reaches further.
                doorwayModel.materials[i].maps[MATERIAL_MAP_EMISSION].texture = gWallDynamic.tex;
        }
    }else{
        setLightmap(doorwayModel); //normal raycast lighting
        setLightmap(shopDoor);
    }



    //setLightmap(floorModel);
    //setLightmap(wallModel);
    setLightmap(windowModel);

    setLightmap(launcherModel);
    setLightmap(barrelModel);
    setLightmap(brokeModel);
    setLightmap(boxModel);
    setLightmap(woodFloor);
    setLightmap(woodWall);
    setLightmap(woodWallHalf);
    setLightmap(woodDoorWay);
    setLightmap(tableSet);
    setLightmap(cratePile);
    setLightmap(stool);
    setLightmap(bonePile);
    setLightmap(candelabra);
    setLightmap(cannonballs);
    setLightmap(shopDoor);
    setLightmap(lampModel);


    // Per-level uniforms for lighting shader
    Shader& use = windowModel.materials[0].shader;


    int locGrid   = GetShaderLocation(use, "gridBounds");
    int locDynStr = GetShaderLocation(use, "dynStrength");
    int locAmb    = GetShaderLocation(use, "ambientBoost");

    float grid[4] = {
        gDynamic.minX, gDynamic.minZ,
        gDynamic.sizeX ? 1.0f / gDynamic.sizeX : 0.0f,
        gDynamic.sizeZ ? 1.0f / gDynamic.sizeZ : 0.0f
    };

    float dynStrength  = lightConfig.dynStrength;
    float ambientBoost = lightConfig.ambient;

    if (locGrid   >= 0) SetShaderValue(use, locGrid,   grid,        SHADER_UNIFORM_VEC4);
    if (locDynStr >= 0) SetShaderValue(use, locDynStr, &dynStrength,  SHADER_UNIFORM_FLOAT);
    if (locAmb    >= 0) SetShaderValue(use, locAmb,    &ambientBoost, SHADER_UNIFORM_FLOAT);


}



void ResourceManager::UpdateShaders(Camera& camera){
    //SetWaterShaderValues(camera); //update water every frame
    //runs every frame, updates all shaders

    Shader& terrainShader = R.GetShader("terrainShader");
    Vector3 camPos = camera.position;

    //terrain fog locs
    int camPosLoc = GetShaderLocation(terrainShader, "cameraPos");
    int tFogStartLoc = GetShaderLocation(terrainShader, "u_FogStart");
    int fogColorLoc = GetShaderLocation(terrainShader, "u_SkyColorHorizon");
    int fogColorTopLoc = GetShaderLocation(terrainShader, "u_SkyColorTop");
    int useFogLoc = GetShaderLocation(terrainShader, "u_UseFog");
    int locCam_Terrain = GetShaderLocation(terrainShader, "cameraPos");

    float terrainFogStart = (currentGameState == GameState::Menu) ? GameSettings::terrainFogStartMenu : GameSettings::terrainFogStart;
    int useFog = GameSettings::useFog;//1;//(currentGameState == GameState::Menu) ? 0 : 1; //dont render fog in menu.

    SetShaderValue( terrainShader, useFogLoc, &useFog, SHADER_UNIFORM_INT);

    //SetShaderValue(R.GetShader("treeShader"), fogStartLoc, &fogStart, SHADER_UNIFORM_FLOAT);
    Vector3 fogColor = ShaderSetup::GetCurrentSkyFogColor();
    Vector3 topFogColor = ShaderSetup::GetCurrentSkyTopFogColor();
    SetShaderValue(terrainShader, fogColorLoc, &fogColor, SHADER_UNIFORM_VEC3); //use current sky color
    SetShaderValue(terrainShader, fogColorTopLoc, &topFogColor, SHADER_UNIFORM_VEC3);
    SetShaderValue(terrainShader, tFogStartLoc, &terrainFogStart, SHADER_UNIFORM_FLOAT);
    //distance based desaturation on terrain needs camera pos
    SetShaderValue(terrainShader, camPosLoc, &camPos, SHADER_UNIFORM_VEC3);


    //tree shadows
    // Once (cache locations)
    int locShadow      = GetShaderLocation(terrainShader, "u_ShadowMask");
    int locWorldMinXZ  = GetShaderLocation(terrainShader, "u_WorldMinXZ");
    int locWorldSizeXZ = GetShaderLocation(terrainShader, "u_WorldSizeXZ");

    
    // Per-frame before drawing terrain:
    Vector2 worldMinXZ  = { gTreeShadowMask.worldXZBounds.x, gTreeShadowMask.worldXZBounds.y };
    Vector2 worldSizeXZ = { gTreeShadowMask.worldXZBounds.width, gTreeShadowMask.worldXZBounds.height };

    SetShaderValue(terrainShader, locWorldMinXZ,  &worldMinXZ,  SHADER_UNIFORM_VEC2);
    SetShaderValue(terrainShader, locWorldSizeXZ, &worldSizeXZ, SHADER_UNIFORM_VEC2);
    SetShaderValueTexture(terrainShader, locShadow, gTreeShadowMask.rt.texture);

    //distance fog

    float nightDarkness = ShaderSetup::gSky.skyTransition;

    SetShaderValue(terrainShader,GetShaderLocation(terrainShader, "u_TerrainNightDarkness"),&nightDarkness,SHADER_UNIFORM_FLOAT);
    SetShaderValue(terrainShader, locCam_Terrain, &camPos, SHADER_UNIFORM_VEC3);

}

void ResourceManager::UnloadRenderTextures()
{
    for (auto& [name, ptr] : _renderTextures)
    {
        if (ptr && ptr->id != 0)
            UnloadRenderTexture(*ptr);
    }
    _renderTextures.clear();
}


void ResourceManager::UnloadAll()
{
    UnloadContainer(_textures, ::UnloadTexture);
    UnloadContainer(_models, ::UnloadModel);

    UnloadContainer(_shaders, [](Shader shader) {
        if (shader.id != 0 && shader.id != rlGetShaderIdDefault()) {
            ::UnloadShader(shader);
        }
    });

    _fallbackShader = {}; // Forget the reference; raylib owns it.

    R.UnloadRenderTextures();
    UnloadAllFonts();

    if (_fallbackModel.meshCount > 0) {
        UnloadModel(_fallbackModel);
        _fallbackModel = {};
    }

    if (_fallbackTex.id != 0) {
        UnloadTexture(_fallbackTex);
        _fallbackTex = {};
    }

    _fallbackReady = false;
}


ResourceManager::~ResourceManager() {
    UnloadAll();
}

