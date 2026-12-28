#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace SpawnEnv {

enum class Abi { Legacy11Arg, Packed3Arg };

constexpr Abi ForSteamClientHash(std::string_view hash) noexcept {
    if (hash == "ebf46f84606e4dc49ebd551f6621f7ca5c19927d572a49f0aa4925ce9414096c" || // Steam 1794424036
        hash == "669fa08e259277fbf5a1dfe15ce88afe734e89151194304b44d92f418dcc985b" || // Steam 1794536281
        hash == "ab7eded105e9c88bcd7a45fb34fc52a339ac99142725c53265ae98bf49f4d6b5" || // Steam 1797451042
        hash == "86733271337f4da121be79dbf1112373ffe1dc96484e4f5d8882f4bdafe0a8b1")   // Steam 1797911173
    {
        return Abi::Packed3Arg;
    }
    return Abi::Legacy11Arg;
}

// Verified prefix layout of the second argument (RDX) passed to
// CUser::BuildSpawnEnvBlock on Steam 1794424036 and 1794536281:
//   +0x00: uint64_t gameId         (SteamGameId / SteamAppId)
//   +0x08: uint64_t secondaryId
//   +0x10: uint64_t overlayGameId  (SteamOverlayGameId)
struct PackedParams {
    std::uint64_t gameId;
    std::uint64_t secondaryId;
    std::uint64_t overlayGameId;
};
static_assert(offsetof(PackedParams, gameId) == 0x00, "gameId offset mismatch");
static_assert(offsetof(PackedParams, overlayGameId) == 0x10, "overlayGameId offset mismatch");

constexpr bool IsSteamAppWithId(std::uint64_t rawGameId, std::uint32_t expectedAppId) noexcept {
    const auto type = static_cast<std::uint32_t>((rawGameId >> 24) & 0xFFu);
    const auto appId = static_cast<std::uint32_t>(rawGameId & 0xFFFFFFu);
    return type == 0 && appId == expectedAppId;
}

constexpr std::uint64_t WithAppId(std::uint64_t rawGameId, std::uint32_t newAppId) noexcept {
    return (rawGameId & ~std::uint64_t{0xFFFFFFu}) | (static_cast<std::uint64_t>(newAppId) & 0xFFFFFFu);
}

// Rewrites overlayGameId in place if it is a Steam App matching expectedAppId,
// storing the previous raw value in previousRaw so callers can restore it.
inline bool TryRewriteOverlayAppId(PackedParams* params,
                                   std::uint32_t expectedAppId,
                                   std::uint32_t replacementAppId,
                                   std::uint64_t& previousRaw) noexcept {
    if (!params || !replacementAppId) return false;
    if (!IsSteamAppWithId(params->overlayGameId, expectedAppId)) return false;
    previousRaw = params->overlayGameId;
    params->overlayGameId = WithAppId(previousRaw, replacementAppId);
    return true;
}

} // namespace SpawnEnv
