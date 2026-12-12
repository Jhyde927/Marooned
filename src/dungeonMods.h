#pragma once
#include "level.h"
#include <cstdint>
#include <unordered_set>

struct ColorHash {
   constexpr uint64_t operator () (const Color &c) const noexcept {
      return ((uint64_t)c.r) | ((uint64_t)c.g) << 8 | ((uint64_t)c.b) << 16 | ((uint64_t)c.a) << 24;
   }
};

struct ColorEquals {
   constexpr bool operator () (const Color &a, const Color &b) const noexcept {
      return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
   }
};

extern std::unordered_set<Color, ColorHash, ColorEquals> dungeonColorSet;
extern std::vector<LevelData> modData;
extern std::vector<PreviewInfo> modPreviewInfo;

void constructDungeonColorSet();
void loadModLevels();
