#pragma once

#include <filesystem>
#include <string>

namespace ll::mod {
class NativeMod;
}

namespace xbf {

// This plugin as LeviLamina knows it: its logger, its folders.
ll::mod::NativeMod& self();

std::filesystem::path dataDir();
std::string           modVersion(); // "" when the manifest has none

} // namespace xbf
