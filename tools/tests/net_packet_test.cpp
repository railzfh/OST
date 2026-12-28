#include "Steam/NetPacket.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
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

template<class T>
void Store(std::array<std::byte, 48>& bytes, std::size_t offset, T value) {
    std::memcpy(bytes.data() + offset, &value, sizeof(value));
}

bool CheckPacket(std::string_view hash, std::size_t dataOffset,
                 std::size_t sizeOffset, const char* label) {
    std::array<std::byte, 48> raw;
    raw.fill(std::byte{0xA5});
    std::uint8_t originalData[]{0x01, 0x00, 0x00, 0x80, 0, 0, 0, 0};
    std::uint8_t replacement[]{0x02, 0x00, 0x00, 0x80};
    Store(raw, dataOffset, static_cast<std::uint8_t*>(originalData));
    Store(raw, sizeOffset, std::uint32_t{8});
    const auto original = raw;

    NetPacket::View packet(raw.data(), NetPacket::ForSteamClientHash(hash));
    if (packet.Data() != originalData || packet.Size() != 8) {
        std::printf("FAIL: %s packet payload read at wrong offsets\n", label);
        return false;
    }

    packet.SetData(replacement);
    packet.SetSize(4);
    auto expected = original;
    Store(expected, dataOffset, static_cast<std::uint8_t*>(replacement));
    Store(expected, sizeOffset, std::uint32_t{4});
    if (raw != expected || packet.Data() != replacement || packet.Size() != 4) {
        std::printf("FAIL: %s replacement corrupted adjacent fields\n", label);
        return false;
    }

    // Both carrier injection paths must restore the original packet fields.
    packet.SetData(originalData);
    packet.SetSize(8);
    if (raw != original) {
        std::printf("FAIL: %s carrier fields were not restored\n", label);
        return false;
    }
    return true;
}
} // namespace

int main() {
    static_assert(sizeof(void*) == 8, "Steam client packets are x64");
    bool ok = true;
    ok &= CheckPacket("older-client-hash", 0x08, 0x10, "legacy");
    ok &= CheckPacket(kClient1792618285, 0x10, 0x18, "1792618285");
    ok &= CheckPacket(kClient1794424036, 0x10, 0x18, "1794424036");
    ok &= CheckPacket(kClient1794536281, 0x10, 0x18, "1794536281");
    ok &= CheckPacket(kClient1797451042, 0x10, 0x18, "1797451042");
    ok &= CheckPacket(kClient1797911173, 0x10, 0x18, "1797911173");
    ok &= CheckPacket("", 0x08, 0x10, "missing hash");
    // A nearby hash must not accidentally select an unverified ABI.
    ok &= CheckPacket("669fa08e259277fbf5a1dfe15ce88afe734e89151194304b44d92f418dcc985c",
                      0x08, 0x10, "different client");
    if (!ok) return 1;
    std::puts("PASS: legacy/current payload access, adjacent fields and carrier restoration");
    return 0;
}
