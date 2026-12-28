#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>

namespace NetPacket {
enum class Layout { Legacy, Offset10, Steam1792618285 = Offset10 };

constexpr Layout ForSteamClientHash(std::string_view hash) noexcept {
    if (hash == "253e0a11a4415b38c78a42f7bdd6ecc426455f06c1ba6453a48090df3142dbbc" || // Steam 1792618285
        hash == "ebf46f84606e4dc49ebd551f6621f7ca5c19927d572a49f0aa4925ce9414096c" || // Steam 1794424036
        hash == "669fa08e259277fbf5a1dfe15ce88afe734e89151194304b44d92f418dcc985b" || // Steam 1794536281
        hash == "ab7eded105e9c88bcd7a45fb34fc52a339ac99142725c53265ae98bf49f4d6b5" || // Steam 1797451042
        hash == "86733271337f4da121be79dbf1112373ffe1dc96484e4f5d8882f4bdafe0a8b1")   // Steam 1797911173
    {
        return Layout::Offset10;
    }
    return Layout::Legacy;
}

// Operate on the original packet address; never pass an adjusted view to Steam.
class View {
public:
    View(void* packet, Layout layout) noexcept
        : packet_(static_cast<std::byte*>(packet)),
          dataOffset_(layout == Layout::Offset10 ? 0x10u : 0x08u) {}

    std::uint8_t* Data() const noexcept {
        std::uint8_t* value;
        std::memcpy(&value, packet_ + dataOffset_, sizeof(value));
        return value;
    }
    std::uint32_t Size() const noexcept {
        std::uint32_t value;
        std::memcpy(&value, packet_ + dataOffset_ + sizeof(void*), sizeof(value));
        return value;
    }
    void SetData(std::uint8_t* value) const noexcept {
        std::memcpy(packet_ + dataOffset_, &value, sizeof(value));
    }
    void SetSize(std::uint32_t value) const noexcept {
        std::memcpy(packet_ + dataOffset_ + sizeof(void*), &value, sizeof(value));
    }
private:
    std::byte* packet_;
    std::size_t dataOffset_;
};
} // namespace NetPacket
