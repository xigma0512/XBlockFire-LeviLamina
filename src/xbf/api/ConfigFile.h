#pragma once

#include "xbf/api/Mod.h"
#include "xbf/api/SafeFile.h"

#include "ll/api/Config.h"
#include "ll/api/io/Logger.h"
#include "ll/api/mod/NativeMod.h"

namespace xbf {

namespace detail {
// Missing fields get their default and are written back, like after a new `version`. A file with a
// mistake is left alone: the defaults apply, the reason is logged, and the answer is false.
template <ll::config::IsConfig T>
bool loadJson(T& config, std::filesystem::path const& path) {
    using Json = nlohmann::ordered_json;
    config     = T{}; // not what was read before the plugin was disabled
    auto& mod  = self();
    auto  name = path.filename().string();
    auto  text = ll::file_utils::readFile(path);
    if (!text || text->empty()) {
        ll::config::saveConfig(config, path);
        return true;
    }
    auto data = Json::parse(*text, nullptr, false, true); // no exceptions, comments allowed
    if (!data.is_object()) {
        mod.getLogger().error("{} is not valid JSON: using the defaults", name);
        return false;
    }
    Json merged = ll::reflection::serialize<Json>(config).value();
    merged.merge_patch(data);
    merged["version"] = config.version;

    T loaded = config;
    if (auto result = ll::reflection::deserialize(loaded, merged); !result) {
        mod.getLogger().error("{}: {}: using the defaults", name, result.error().message());
        return false;
    }
    config = loaded;
    if (nlohmann::json(merged) != nlohmann::json(data)) ll::config::saveConfig(config, path);
    return true;
}
} // namespace detail

// config/<name>: what the owner of the server sets. Written with the defaults when there is none.
template <ll::config::IsConfig T>
void loadConfigFile(T& config, char const* name) {
    detail::loadJson(config, self().getConfigDir() / name);
}

// The settings were changed in the game. When the file has a mistake, what its owner wrote is kept as <name>.bak; without
// that copy nothing is written. The answer is false when the file is still the old one.
template <ll::config::IsConfig T>
bool saveConfigFile(T const& config, char const* name) {
    auto path = self().getConfigDir() / name;
    if (T ignored; !detail::loadJson(ignored, path)) {
        auto            backup = path;
        std::error_code error;
        std::filesystem::copy_file(path, backup += ".bak", std::filesystem::copy_options::overwrite_existing, error);
        if (error) {
            self().getLogger().error("{} has a mistake and could not be copied to {}: not written", name, backup.filename().string());
            return false;
        }
        self().getLogger().warn("{}: replaced, the old one is {}", name, backup.filename().string());
    }
    bool saved = replaceFile(path, ll::reflection::serialize<nlohmann::ordered_json>(config).value().dump(4));
    if (!saved) self().getLogger().error("{} could not be written", name);
    return saved;
}

// data/<name>: what the plugin remembers. Nothing is written when there is none.
template <ll::config::IsConfig T>
void loadDataFile(T& data, char const* name) {
    auto            path = dataDir() / name;
    std::error_code ignored;
    if (std::filesystem::exists(path, ignored)) detail::loadJson(data, path);
    else data = T{};
}

template <ll::config::IsConfig T>
void saveDataFile(T const& data, char const* name) {
    if (!ll::config::saveConfig(data, dataDir() / name)) self().getLogger().warn("{} could not be written", name);
}

} // namespace xbf
