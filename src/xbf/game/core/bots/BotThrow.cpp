#include "xbf/game/core/bots/BotThrow.h"

#include "xbf/api/Actors.h"
#include "xbf/api/Items.h"
#include "xbf/api/Math.h"
#include "xbf/api/Scheduler.h"
#include "xbf/api/SimulatedPlayers.h"
#include "xbf/game/combat/weapon/systems/ItemRaise.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeFlight.h"
#include "xbf/game/combat/weapon/systems/grenade/GrenadeSystem.h"
#include "xbf/game/core/shop/ShopCatalog.h"

#include "mc/world/actor/player/Player.h"

#include <cmath>
#include <numbers>

namespace xbf::game {

namespace {
constexpr double LOWEST = -80, HIGHEST = 84, STRIDE = 4; // degrees: off the ground at its feet, or over a wall
constexpr double FINEST     = 1;
constexpr int    PER_TICK   = 2; // angles
constexpr int    HOLDS      = 8;  // ticks: the pin
constexpr int    LETS_GO    = 5;  // ticks until the behavior pack has thrown it
constexpr int    GIVES_UP   = 40; // ticks, when it does not get the grenade in the hand
constexpr double HAS_MOVED  = 0.05; // blocks: it slides on a little after it has stopped

std::uint64_t now() { return scheduler().currentTick(); }

Vec3 viewTo(Vec3 const& from, Vec3 const& target, double degrees) {
    double angle = degrees * std::numbers::pi / 180;
    Vec3   way   = math::sub(target, from);
    way.y        = 0;
    way          = math::scale(math::normalize(way), std::cos(angle));
    return math::v3(way.x, std::sin(angle), way.z);
}
} // namespace

void BotThrow::start(Player& bot, std::string const& productId, Vec3 const& target, double within) {
    stop(bot);
    mStep      = Step::Aiming;
    mHasThrown = false;
    mProduct   = productId;
    mTarget    = target;
    mWithin    = within;
    mUntil     = now() + GIVES_UP;
    mStride    = 0;
    mView.reset();
}

bool BotThrow::tryNext(Player& bot) {
    // Standing still, with the head where it is when it throws. After a push it begins again.
    Vec3 eyes = headLocation(bot);
    if (mStride == 0 || math::distance(eyes, mFrom) > HAS_MOVED) {
        mFrom = eyes;
        mMiss = 1000;
        mView.reset();
        mAngles.clear();
        mStride = STRIDE;
        for (double angle = HIGHEST; angle >= LOWEST; angle -= STRIDE) mAngles.push_back(angle);
    }
    for (int i = 0; i < PER_TICK && !mAngles.empty(); ++i) tryOne(bot);
    return !mAngles.empty();
}

// Of those that end up near enough the one that is there first, otherwise the nearest.
void BotThrow::tryOne(Player& bot) {
    double angle = mAngles.back();
    mAngles.pop_back();
    Vec3 view = viewTo(mFrom, mTarget, angle);
    if (auto end = GrenadeFlight::endOf(dimensionOf(bot), mFrom, view, GrenadeSystem::triggerOf(mProduct))) {
        double miss     = math::distance(end->at, mTarget);
        bool   isSooner = end->ticks < mFlies || (end->ticks == mFlies && miss < mMiss);
        if (miss <= mWithin && mMiss <= mWithin ? isSooner : miss < mMiss) {
            mView  = view;
            mMiss  = miss;
            mAngle = angle;
            mFlies = end->ticks;
        }
    }
    if (mAngles.empty() && mStride > FINEST && mMiss < 100) { // once more, closer to the best one
        mStride /= 2;
        mAngles = {mAngle - mStride, mAngle + mStride};
    }
}

void BotThrow::update(Player& bot) {
    if (mStep == Step::Idle) return;
    auto const* product = ShopCatalogLookup::getProduct(mProduct);
    if (!product || (mStep != Step::LettingGo && typeOf(getSlot(bot, product->slot)) != product->itemStackTypeId)) return stop(bot);
    if (mView) simulated::lookAt(bot, math::add(headLocation(bot), math::scale(*mView, 10)));

    switch (mStep) {
    case Step::Aiming: {
        if (isSneaking(bot)) return simulated::sneak(bot, false); // thrown underhand it does not get far
        bool isInHand = selectedSlot(bot) == product->slot;
        if (!isInHand) {
            if (isUsingItem(bot)) simulated::release(bot);
            simulated::selectSlot(bot, product->slot);
        }
        bool triesOn = tryNext(bot);
        if (triesOn || !isInHand || !ItemRaise::isRaised(bot)) {
            if (now() >= mUntil) stop(bot);
            return;
        }
        if (mMiss > mWithin) return stop(bot);
        simulated::use(bot);
        mStep  = Step::Holding;
        mUntil = now() + HOLDS;
        return;
    }
    case Step::Holding:
        if (now() < mUntil) return;
        if (!isUsingItem(bot)) return stop(bot);
        simulated::release(bot);
        mStep      = Step::LettingGo;
        mUntil     = now() + LETS_GO;
        mHasThrown = true;
        if (mProduct == "flashbang") mFlashEnd = now() + LETS_GO + GrenadeSystem::triggerOf(mProduct).fuse;
        if (mProduct == "fragmentation") mBlastEnd = now() + LETS_GO + GrenadeSystem::triggerOf(mProduct).fuse;
        if (mProduct == "incendiary_grenade") mBlastEnd = now() + LETS_GO + mFlies;
        return;
    default:
        if (now() >= mUntil) mStep = Step::Idle;
    }
}

void BotThrow::stop(Player& bot) {
    // Something else in the hand before the button is let go: the behavior pack does not throw it.
    if (mStep == Step::Holding) {
        simulated::selectSlot(bot, 0);
        if (isUsingItem(bot)) simulated::release(bot);
    }
    mStep = Step::Idle;
}

bool BotThrow::awaitsBlast() const { return now() < mBlastEnd; }

std::optional<Vec3> BotThrow::flash() const {
    if (now() >= mFlashEnd) return std::nullopt;
    return mTarget;
}

} // namespace xbf::game
