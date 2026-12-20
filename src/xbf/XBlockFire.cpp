#include "xbf/XBlockFire.h"

#include "ll/api/mod/RegisterHelper.h"

namespace xbf {

XBlockFire& XBlockFire::getInstance() {
    static XBlockFire instance;
    return instance;
}

bool XBlockFire::load() {
    getSelf().getLogger().info("Loading XBlockFire...");
    return true;
}

bool XBlockFire::enable() {
    getSelf().getLogger().info("XBlockFire enabled");
    return true;
}

bool XBlockFire::disable() { return true; }

} // namespace xbf

LL_REGISTER_MOD(xbf::XBlockFire, xbf::XBlockFire::getInstance());
