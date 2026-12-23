#pragma once

#include "xbf/XBlockFire.h"

#include "ll/api/Config.h"
#include "ll/api/io/Logger.h"

namespace xbf {

// Reads config/<name> into `config`, which holds the defaults. Missing fields get their default and are written back,
// like after a new `version`. A file with a mistake is left alone: the defaults apply and the reason is logged.
template <ll::config::IsConfig T>
void loadConfigFile(T& config, char const* name) {
    using Json   = nlohmann::ordered_json;
    auto& self   = XBlockFire::getInstance().getSelf();
    auto  path   = self.getConfigDir() / name;
    auto  text   = ll::file_utils::readFile(path);
    if (!text || text->empty()) {
        ll::config::saveConfig(config, path);
        return;
    }
    auto data = Json::parse(*text, nullptr, false, true); // no exceptions, comments allowed
    if (!data.is_object()) {
        self.getLogger().error("{} is not valid JSON: using the defaults", name);
        return;
    }
    Json merged = ll::reflection::serialize<Json>(config).value();
    merged.merge_patch(data);
    merged["version"] = config.version;

    T loaded = config;
    if (auto result = ll::reflection::deserialize(loaded, merged); !result) {
        self.getLogger().error("{}: {}: using the defaults", name, result.error().message());
        return;
    }
    config = loaded;
    if (nlohmann::json(merged) != nlohmann::json(data)) ll::config::saveConfig(config, path);
}

} // namespace xbf
