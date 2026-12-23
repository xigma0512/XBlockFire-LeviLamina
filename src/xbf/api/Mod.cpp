#include "xbf/api/Mod.h"

#include "ll/api/mod/NativeMod.h"

namespace xbf {

ll::mod::NativeMod& self() {
    static auto& mod = *ll::mod::NativeMod::current();
    return mod;
}

} // namespace xbf
