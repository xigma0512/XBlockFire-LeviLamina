// TEMPORARY, never to be merged: how long may the text of a boss bar be? (investigation of disconnect 122)
#include "xbf/api/Actors.h"
#include "xbf/api/Output.h"
#include "xbf/api/Server.h"

#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/io/Logger.h"
#include "ll/api/service/Bedrock.h"
#include "mc/deps/cereal/ReflectionCtx.h"
#include "mc/deps/core/utility/BinaryStream.h"
#include "mc/network/MinecraftPackets.h"
#include "mc/network/NetworkSystem.h"
#include "mc/network/packet/BossEventPacket.h"
#include "mc/network/packet/SetTitlePacket.h"
#include "mc/server/commands/CommandOrigin.h"
#include "mc/server/commands/CommandOutput.h"
#include "mc/server/commands/CommandPermissionLevel.h"
#include "mc/world/actor/player/Player.h"

#include <format>

namespace xbf::game::BossTextProbe {

struct Param {
    int  chars;
    int  bytesPerChar; // 1 or 3
    bool send;         // to everybody, else only through this server's own parser
};

std::string textOf(int chars, int bytesPerChar) {
    std::string text;
    for (int i = 0; i < chars; ++i) text += bytesPerChar == 3 ? "殺" : "x";
    return text;
}

std::string parse(std::string const& text, SerializationMode mode) {
    auto network = ll::service::getNetworkSystem();
    if (!network) return "no network";
    auto const& ctx = *network->mReflectionCtx;
    auto pkt = std::static_pointer_cast<BossEventPacket>(MinecraftPackets::createPacket(MinecraftPacketIds::BossEvent));
    pkt->mBossID->rawID           = 1;
    pkt->mEventType               = BossEventUpdateType::Add;
    pkt->mHealthPercent           = 1.0f;
    pkt->mName->mUnredactedString = text;
    BinaryStream out;
    pkt->writeWithSerializationMode(out, ctx, mode);
    auto back = std::static_pointer_cast<BossEventPacket>(MinecraftPackets::createPacket(MinecraftPacketIds::BossEvent));
    back->setSerializationMode(mode);
    ReadOnlyBinaryStream in(out.mBuffer, true);
    auto result = back->read(in, ctx);
    auto got = back->mName->mUnredactedString.size();
    return std::format("wrote {} bytes, max {}, read {} ({} text bytes back)", out.mBuffer.size(), pkt->getMaxSize(),
                       result ? "OK" : "FAILED: " + result.error().code().message(), got);
}

// Is this the text of a title accepted?
std::string parseTitle(std::string const& text) {
    auto network = ll::service::getNetworkSystem();
    if (!network) return "no network";
    auto const& ctx = *network->mReflectionCtx;
    auto pkt        = std::static_pointer_cast<SetTitlePacket>(MinecraftPackets::createPacket(MinecraftPacketIds::SetTitle));
    pkt->mType      = SetTitlePacketPayload::TitleType::Title;
    pkt->mTitleText = text;
    BinaryStream out;
    pkt->write(out, ctx);
    auto                 back = MinecraftPackets::createPacket(MinecraftPacketIds::SetTitle);
    ReadOnlyBinaryStream in(out.mBuffer, true);
    return std::format("title: wrote {} bytes, read {}", out.mBuffer.size(), back->read(in, ctx) ? "OK" : "FAILED");
}

void registerCommands() {
    ll::command::CommandRegistrar::getInstance(false)
        .getOrCreateCommand("xblockfire:debug.bosstext", "[test] boss bar text", CommandPermissionLevel::GameDirectors)
        .overload<Param>()
        .required("chars")
        .required("bytesPerChar")
        .required("send")
        .execute([](CommandOrigin const&, CommandOutput& output, Param const& p) {
            auto text = textOf(p.chars, p.bytesPerChar);
            auto def  = std::static_pointer_cast<BossEventPacket>(MinecraftPackets::createPacket(MinecraftPacketIds::BossEvent));
            logger().info("bosstext {} chars x {} byte: default mode {}", p.chars, p.bytesPerChar, (int)def->getSerializationMode());
            logger().info("  mode 5: {}", parse(text, SerializationMode::CerealOnly));
            logger().info("  mode 5: {}", parseTitle(text));
            if (p.send)
                for (auto* player : allPlayers()) setBossBarText(*player, text);
            output.success("done");
        });
}

} // namespace xbf::game::BossTextProbe
