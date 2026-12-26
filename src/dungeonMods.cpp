#include "dungeonMods.h"
#include "dungeonColors.h"
#include "world.h"
#include <filesystem>
#include <fstream>

std::vector<LevelData> LoadModLevels() {
   std::unordered_map<std::string, LevelData> modData;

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
      if (width != height ||
         (width != 16 && width != 32 && width != 48 && width != 64))
      {
         TraceLog(LOG_ERROR,
            "Invalid mod map size: %dx%d. Supported sizes are "
            "16x16, 32x32, 48x48 and 64x64.",
            width, height);

         UnloadImage(level);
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
      modData[name] = LevelData{
         file.path().stem().string(),
         "assets/heightmaps/blank.png",
         file.path().string().c_str(),
         playerPosition,
         180.0f, //starting player rot for bridgeTest is default now. facing south. 
         {0,0,0},
         0,
         true,
         {},
         (int)modData.size(),
         0,
         {},
         name != "bridgeTest", // hasCeiling, 
      };
      UnloadImage(level);
   }

   // Handle mod ordering based on order.txt
   std::vector<LevelData> mods;
   auto push = [&](LevelData &&data) {
      mods.push_back(data);
      mods.back().levelIndex = mods.size() - 1;
      mods.back().nextLevel = mods.size();
   };

   std::ifstream order ("mods/order.txt");
   if (!order) {
      TraceLog(LOG_ERROR, "File 'mods/order.txt' does not exist, but is vital for defined level order. Without it the levels might be ordered randomly. See 'mods/README.md' for more info.");
      for (auto &[_, data]: modData) {
         push(std::move(data));
      }
      if (!mods.empty()) mods.back().nextLevel = 0;
      modData.clear(); // mod data is garbage at this point due to moves. just don't use it
      return mods;
   }

   std::string line;
   while (std::getline(order, line)) {
      if (auto it = modData.find(line); it != modData.end()) {
         push(std::move(it->second));
         modData.erase(it);
      }
      else {
         TraceLog(LOG_ERROR, "File 'mods/order.txt' contains line '%s', but no such mod exists.", line.c_str());
      }
   }

   // just randomly throw all of the leftovers in there
   if (!modData.empty()) {
      TraceLog(LOG_ERROR, "File 'mods/order.txt' did not define all mods. There are %zu leftovers.", modData.size());
   }
   
   for (auto &[_, data]: modData) {
      push(std::move(data));
   }

   if (!mods.empty()) mods.back().nextLevel = 0;
   modData.clear(); // mod data is garbage at this point due to moves. just don't use it
   return mods;
}
