#pragma once

#include "ll/api/mod/NativeMod.h"

namespace xbf {

class XBlockFire {
public:
    static XBlockFire& getInstance();

    XBlockFire() : mSelf(*ll::mod::NativeMod::current()) {}

    [[nodiscard]] ll::mod::NativeMod& getSelf() const { return mSelf; }

    bool load();
    bool enable();
    bool disable();

private:
    ll::mod::NativeMod& mSelf;
};

} // namespace xbf
