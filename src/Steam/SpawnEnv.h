#pragma once

#include "Steam/Types.h"

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace SpawnEnv {

enum class Abi { Legacy11Arg, Packed3Arg };

constexpr Abi ForSteamClientHash(std::string_view hash) noexcept {
    if (hash == "ebf46f84606e4dc49ebd551f6621f7ca5c19927d572a49f0aa4925ce9414096c" || // Steam 1794424036
        hash == "669fa08e259277fbf5a1dfe15ce88afe734e89151194304b44d92f418dcc985b")   // Steam 1794536281
    {
        return Abi::Packed3Arg;
    }
    return Abi::Legacy11Arg;
}

// Verified prefix layout of the second argument (RDX) passed to
// CUser::BuildSpawnEnvBlock on Steam 1794424036 and 1794536281:
//   +0x00: uint64 gameId         (SteamGameId / SteamAppId)
//   +0x08: uint64 secondaryId
//   +0x10: uint64 overlayGameId  (SteamOverlayGameId)
struct PackedParams {
    uint64 gameId;
    uint64 secondaryId;
    uint64 overlayGameId;
};
static_assert(offsetof(PackedParams, gameId) == 0x00, "gameId offset mismatch");
static_assert(offsetof(PackedParams, overlayGameId) == 0x10, "overlayGameId offset mismatch");

constexpr bool IsSteamAppWithId(uint64 rawGameId, AppId_t expectedAppId) noexcept {
    const uint32 type = static_cast<uint32>((rawGameId >> 24) & 0xFFu);
    const AppId_t appId = static_cast<AppId_t>(rawGameId & 0xFFFFFFu);
    return type == 0 && appId == expectedAppId;
}

constexpr uint64 WithAppId(uint64 rawGameId, AppId_t newAppId) noexcept {
    return (rawGameId & ~uint64{0xFFFFFFu}) | (static_cast<uint64>(newAppId) & 0xFFFFFFu);
}

// Rewrites overlayGameId in place if it is a Steam App matching expectedAppId,
// storing the previous raw value in previousRaw so callers can restore it.
inline bool TryRewriteOverlayAppId(PackedParams* params,
                                   AppId_t expectedAppId,
                                   AppId_t replacementAppId,
                                   uint64& previousRaw) noexcept {
    if (!params || !replacementAppId) return false;
    if (!IsSteamAppWithId(params->overlayGameId, expectedAppId)) return false;
    previousRaw = params->overlayGameId;
    params->overlayGameId = WithAppId(previousRaw, replacementAppId);
    return true;
}

} // namespace SpawnEnv
