#pragma once

// Found before src/xbf/api/ConfigFile.h: a config comes from the test instead of a file.

#include "FakeApi.h"

#include "ll/api/io/Logger.h" // comes with the real one, too

namespace xbf {

// The defaults, and what the test changes about them.
template <class T>
void loadConfigFile(T& config, char const* name) {
    config = T{};
    if (auto it = fake::world().configs.find(name); it != fake::world().configs.end()) it->second(&config);
}

} // namespace xbf
