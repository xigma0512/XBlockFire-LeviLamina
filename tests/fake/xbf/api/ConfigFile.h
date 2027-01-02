#pragma once

// Found before src/xbf/api/ConfigFile.h: a config comes from the test instead of a file.

#include "FakeApi.h"

#include "ll/api/io/Logger.h" // comes with the real one, too

namespace xbf {

// The defaults, and what the test changes about them.
template <class T>
void loadConfigFile(T& config, char const* name) {
    config = T{};
    if (auto it = fake::baseConfigs().find(name); it != fake::baseConfigs().end()) it->second(&config);
    if (auto it = fake::world().configs.find(name); it != fake::world().configs.end()) it->second(&config);
}

template <class T>
bool saveConfigFile(T const& config, char const* name) {
    fake::setConfig<T>(name, [=](T& loaded) { loaded = config; });
    return !fake::world().diskFull;
}

template <class T>
void loadDataFile(T& data, char const* name) {
    auto it = fake::world().data.find(name);
    data    = it == fake::world().data.end() ? T{} : std::any_cast<T>(it->second);
}

template <class T>
void saveDataFile(T const& data, char const* name) {
    fake::world().data[name] = data;
}

} // namespace xbf
