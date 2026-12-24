#pragma once

// Found before src/xbf/api/ConfigFile.h: a config comes from the test instead of a file.

#include "FakeApi.h"

#include "ll/api/io/Logger.h" // comes with the real one, too

namespace xbf {

// Like the real one, `config` keeps what it holds where the test sets nothing, and always without a file: whoever loads a
// config again has to put the defaults back first.
template <class T>
void loadConfigFile(T& config, char const* name) {
    if (auto it = fake::world().configs.find(name); it != fake::world().configs.end()) it->second(&config);
}

} // namespace xbf
