#include "xbf/game/core/GameModeRegistry.h"

#include <map>

namespace xbf::game::GameModeRegistry {

namespace {
std::map<GameModeEnum, std::shared_ptr<IGameMode>> modes;

class NullGameMode final : public IGameMode {
public:
    [[nodiscard]] GameModeEnum modeId() const override { return GameModeEnum::BombPlant; }
    std::unique_ptr<IPhaseHandler> createIdlePhase() override { return nullptr; }
    std::unique_ptr<IPhaseHandler> createForceStartPhase() override { return nullptr; }
    char const*                    shopClosedReason(Player&) override { return "shop.error.not_buying"; }
};
} // namespace

void registerMode(std::shared_ptr<IGameMode> mode) {
    if (!mode) return;
    modes[mode->modeId()] = std::move(mode);
}

std::shared_ptr<IGameMode> getMode(GameModeEnum modeId) {
    auto it = modes.find(modeId);
    if (it != modes.end()) return it->second;
    it = modes.find(GameModeEnum::BombPlant);
    if (it != modes.end()) return it->second;
    static auto nullMode = std::make_shared<NullGameMode>();
    return nullMode;
}

void clear() { modes.clear(); }

} // namespace xbf::game::GameModeRegistry
