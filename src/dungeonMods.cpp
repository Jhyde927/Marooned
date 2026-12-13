#include "dungeonMods.h"
#include "dungeonColors.h"
#include "world.h"
#include <filesystem>

std::vector<LevelData> LoadModLevels() {
   std::vector<LevelData> modData;
   
   const Color playerColor = dungeonColors::ColorOf(dungeonColors::Code::PlayerStart);
   const Color exitColor = dungeonColors::ColorOf(dungeonColors::Code::NextLevelOrange);

   for (const auto &file: std::filesystem::recursive_directory_iterator("mods/")) {
      // Only allow PNG files as they are lossless
      if (!file.is_regular_file() || file.path().extension() != ".png") {
         continue;
      }

      Image level = LoadImage(file.path().string().c_str());

      // The image failed to load. Probably not actually a PNG
      if (!IsImageValid(level)) {
         TraceLog(LOG_ERROR, "Could not load mod '%s'.", file.path().string().c_str());
         continue;
      }

      const int width = level.width;
      const int height = level.height;

      // The image is not the right size
      if ((width != 32 || height != 32) && (width != 48 || height != 48) && (width != 64 || height != 64)) {
         TraceLog(LOG_ERROR, "Mod image file '%s' is not the right size. It is %dx%d but supported formats are 32x32, 48x48 and 64x64.", file.path().string().c_str(), width, height);
         continue;
      }

      const int size = width * height;
      const Color *pixels = (Color*)level.data;
      Vector3 playerPosition = {0, 0, 0};
      int playerCount = 0;
      int exitCount = 0;
      bool failed = false;

      // Check whether all colors are valid dungeon colors. Will not load the mod file if
      // any of the colors aren't
      for (int i = 0; i < size; ++i) {
         const Color &color = pixels[i];

         if (dungeonColors::Equals(color, playerColor)) {
            playerCount += 1;
            playerPosition = {float(i % width) * tileSize, 300.0f, (float)i / width * tileSize};
         }
         exitCount += dungeonColors::Equals(color, exitColor);
      }

      if (failed) {
         continue;
      }

      // A level must have one player and at least one exit
      if (playerCount != 1) {
         TraceLog(LOG_ERROR, "Mod image file '%s' contains %d players, but all levels must contain only 1.", file.path().string().c_str(), playerCount);
         continue;
      }

      if (exitCount <= 0) {
         TraceLog(LOG_ERROR, "Mod image file '%s' contains no exits, but must contain at least one.", file.path().string().c_str());
         continue;
      }

      // The mod is now safe to load
      std::string name = file.path().stem().string();
      std::string textureId = "preview_mod_" + std::to_string(modData.size());
      Texture texture = LoadTextureFromImage(level);
      R.SetTexture(textureId, texture);

      // modPreviewInfo.push_back({
      //    modData.size(),
      //    name,
      //    PreviewKind::DungeonMap,
      //    file.path().string(),
      //    textureId,
      // });

      modData.push_back({
         file.path().stem().string(),
         "assets/heightmaps/blank.png",
         file.path().string().c_str(),
         playerPosition,
         0.0f,
         {0,0,0},
         0,
         true,
         {},
         (int)modData.size(),
         0,
         {},
         true,
      });
      UnloadImage(level);
   }

   // setup mods so on win you go to the next one.
   // the last one will loop back to the first one
   for (size_t i = 0; i < modData.size() - 1; ++i) {
      modData[i].nextLevel = i + 1;
   }
   return modData;
}
