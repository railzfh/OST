#include "Steam/SpawnEnv.h"

#include <cstdint>
#include <cstdio>
#include <string_view>

namespace {
constexpr std::string_view kClient1792618285 =
    "253e0a11a4415b38c78a42f7bdd6ecc426455f06c1ba6453a48090df3142dbbc";
constexpr std::string_view kClient1794424036 =
    "ebf46f84606e4dc49ebd551f6621f7ca5c19927d572a49f0aa4925ce9414096c";
constexpr std::string_view kClient1794536281 =
    "669fa08e259277fbf5a1dfe15ce88afe734e89151194304b44d92f418dcc985b";
constexpr std::string_view kClient1797451042 =
    "ab7eded105e9c88bcd7a45fb34fc52a339ac99142725c53265ae98bf49f4d6b5";
constexpr std::string_view kClient1797911173 =
    "86733271337f4da121be79dbf1112373ffe1dc96484e4f5d8882f4bdafe0a8b1";
constexpr std::uint32_t kOnlineFixAppId = 480;
} // namespace

int main() {
    bool ok = true;

    if (SpawnEnv::ForSteamClientHash(kClient1792618285) != SpawnEnv::Abi::Legacy11Arg) {
        std::puts("FAIL: 1792618285 must use Legacy11Arg");
        ok = false;
    }
    if (SpawnEnv::ForSteamClientHash(kClient1794424036) != SpawnEnv::Abi::Packed3Arg) {
        std::puts("FAIL: 1794424036 must use Packed3Arg");
        ok = false;
    }
    if (SpawnEnv::ForSteamClientHash(kClient1794536281) != SpawnEnv::Abi::Packed3Arg) {
        std::puts("FAIL: 1794536281 must use Packed3Arg");
        ok = false;
    }
    if (SpawnEnv::ForSteamClientHash(kClient1797451042) != SpawnEnv::Abi::Packed3Arg) {
        std::puts("FAIL: 1797451042 must use Packed3Arg");
        ok = false;
    }
    if (SpawnEnv::ForSteamClientHash(kClient1797911173) != SpawnEnv::Abi::Packed3Arg) {
        std::puts("FAIL: 1797911173 must use Packed3Arg");
        ok = false;
    }
    if (SpawnEnv::ForSteamClientHash("669fa08e259277fbf5a1dfe15ce88afe734e89151194304b44d92f418dcc985c")
        != SpawnEnv::Abi::Legacy11Arg) {
        std::puts("FAIL: unverified hash must not select Packed3Arg");
        ok = false;
    }

    // Rewrite OnlineFix AppID 480 -> realAppId while preserving gameId, secondaryId, and upper bits.
    SpawnEnv::PackedParams params{};
    params.gameId = 480;
    params.secondaryId = 0x1122334455667788ull;
    params.overlayGameId = (std::uint64_t{0xABCDEF01u} << 32) | std::uint64_t{480};

    std::uint64_t saved = 0;
    if (!SpawnEnv::TryRewriteOverlayAppId(&params, kOnlineFixAppId, 2483190, saved)) {
        std::puts("FAIL: expected overlayGameId rewrite");
        ok = false;
    }
    if (params.gameId != 480 || params.secondaryId != 0x1122334455667788ull) {
        std::puts("FAIL: adjacent fields corrupted");
        ok = false;
    }
    if (params.overlayGameId != ((std::uint64_t{0xABCDEF01u} << 32) | std::uint64_t{2483190})) {
        std::puts("FAIL: overlayGameId rewrite produced wrong value");
        ok = false;
    }
    params.overlayGameId = saved;
    if (params.overlayGameId != ((std::uint64_t{0xABCDEF01u} << 32) | std::uint64_t{480})) {
        std::puts("FAIL: restore failed");
        ok = false;
    }

    // Non-Steam-App type (type=2 shortcut) with low bits 480 must NOT be rewritten.
    params.overlayGameId = (std::uint64_t{2} << 24) | std::uint64_t{480};
    if (SpawnEnv::TryRewriteOverlayAppId(&params, kOnlineFixAppId, 2483190, saved)) {
        std::puts("FAIL: non-app CGameID must not be rewritten");
        ok = false;
    }

    // Null params must safely return false.
    if (SpawnEnv::TryRewriteOverlayAppId(nullptr, kOnlineFixAppId, 2483190, saved)) {
        std::puts("FAIL: nullptr params must return false");
        ok = false;
    }

    if (!ok) return 1;
    std::puts("PASS: BuildSpawnEnvBlock ABI selection, overlay rewrite, preservation, and restore");
    return 0;
}
