#include "xbf/api/Mod.h"

#include "ll/api/mod/NativeMod.h"

namespace xbf {

ll::mod::NativeMod& self() {
    static auto& mod = *ll::mod::NativeMod::current();
    return mod;
}

std::filesystem::path dataDir() { return self().getDataDir(); }

std::string modVersion() {
    auto const& version = self().getManifest().version;
    return version ? version->to_string() : "";
}

} // namespace xbf
