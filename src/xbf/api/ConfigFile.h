#pragma once

#include "xbf/api/Mod.h"

#include "ll/api/Config.h"
#include "ll/api/io/Logger.h"
#include "ll/api/mod/NativeMod.h"

namespace xbf {

namespace detail {
// Missing fields get their default and are written back, like after a new `version`. A file with a
// mistake is left alone: the defaults apply and the reason is logged.
template <ll::config::IsConfig T>
void loadJson(T& config, std::filesystem::path const& path) {
    using Json = nlohmann::ordered_json;
    config     = T{}; // not what was read before the plugin was disabled
    auto& mod  = self();
    auto  name = path.filename().string();
    auto  text = ll::file_utils::readFile(path);
    if (!text || text->empty()) {
        ll::config::saveConfig(config, path);
        return;
    }
    auto data = Json::parse(*text, nullptr, false, true); // no exceptions, comments allowed
    if (!data.is_object()) {
        mod.getLogger().error("{} is not valid JSON: using the defaults", name);
        return;
    }
    Json merged = ll::reflection::serialize<Json>(config).value();
    merged.merge_patch(data);
    merged["version"] = config.version;

    T loaded = config;
    if (auto result = ll::reflection::deserialize(loaded, merged); !result) {
        mod.getLogger().error("{}: {}: using the defaults", name, result.error().message());
        return;
    }
    config = loaded;
    if (nlohmann::json(merged) != nlohmann::json(data)) ll::config::saveConfig(config, path);
}
} // namespace detail

// config/<name>: what the owner of the server sets. Written with the defaults when there is none.
template <ll::config::IsConfig T>
void loadConfigFile(T& config, char const* name) {
    detail::loadJson(config, self().getConfigDir() / name);
}

// data/<name>: what the plugin remembers. Nothing is written when there is none.
template <ll::config::IsConfig T>
void loadDataFile(T& data, char const* name) {
    auto            path = self().getDataDir() / name;
    std::error_code ignored;
    if (std::filesystem::exists(path, ignored)) detail::loadJson(data, path);
    else data = T{};
}

template <ll::config::IsConfig T>
void saveDataFile(T const& data, char const* name) {
    if (!ll::config::saveConfig(data, self().getDataDir() / name)) self().getLogger().warn("{} could not be written", name);
}

} // namespace xbf
