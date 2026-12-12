#include "dungeonMods.h"
#include "dungeonColors.h"
#include <filesystem>

std::unordered_set<Color, ColorHash, ColorEquals> dungeonColorSet;
std::vector<LevelData> modData;
std::vector<PreviewInfo> modPreviewInfo;

void constructDungeonColorSet() {
   for (int i = 0; i < (int)dungeonColors::Code::count; ++i) {
      dungeonColorSet.insert(ColorOf((dungeonColors::Code)i));
   }
}

void loadModLevels() {
   const Color playerColor = dungeonColors::ColorOf(dungeonColors::Code::PlayerStart);
   const Color exitColor = dungeonColors::ColorOf(dungeonColors::Code::ExitTeal);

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
      int playerCount = 0;
      int exitCount = 0;
      bool failed = false;

      // Check whether all colors are valid dungeon colors. Will not load the mod file if
      // any of the colors aren't
      for (int i = 0; i < size; ++i) {
         const Color &color = pixels[i];
         if (dungeonColorSet.find(color) == dungeonColorSet.end()) {
            TraceLog(LOG_ERROR, "Mod image file '%s' contains invalid color {%d, %d, %d, %d}. For valid colors check the guide in the mods/ folder.", file.path().string().c_str(), color.r, color.g, color.b, color.a);
            failed = true;
            break;
         }

         playerCount += dungeonColors::Equals(color, playerColor);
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

      if (exitCount) {
         TraceLog(LOG_ERROR, "Mod image file '%s' contains no exits, but must contain at least one.", file.path().string().c_str());
         continue;
      }

      // The mod is now safe to load
      std::string name = file.path().stem().string();
      int index = modData.size();
      
      modPreviewInfo.push_back({
         index,
         name,
         PreviewKind::DungeonMap,
         file.path().string(),
         "preview_mod" + std::to_string(index),
      });

      modData.push_back({
         file.path().stem().string(),
         "",
         file.path().string().c_str(),
         {0,0,0},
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
   }
}
