#pragma once
#include <string>

namespace tw {
struct World;
// Plain-text key=value save format (versioned, human readable, endian-independent).
bool saveGame(const World& w, const std::string& path);
bool loadGame(World& w, const std::string& path);
constexpr int kSaveVersion = 1;
}  // namespace tw
