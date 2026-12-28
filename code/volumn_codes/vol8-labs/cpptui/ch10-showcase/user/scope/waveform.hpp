#pragma once

#include <array>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>

namespace cpptui::demo {

enum class Signal : std::uint8_t {
    kClock,
    kData,
    kSelect,
};

struct Channel {
    std::string_view name;
    std::string_view pin;
    Signal           signal;
    std::uint8_t     sample{};
};

// One simulated SPI transfer, most significant bit first. No hardware is opened.
inline constexpr std::array kChannels{
    Channel{.name = "SCK  时钟", .pin = "PA5", .signal = Signal::kClock},
    Channel{.name = "MOSI 发送", .pin = "PA7", .signal = Signal::kData, .sample = 0xB2},
    Channel{.name = "MISO 接收", .pin = "PA6", .signal = Signal::kData, .sample = 0x69},
    Channel{.name = "CS   片选", .pin = "PA4", .signal = Signal::kSelect},
};
inline constexpr int kSampleBits    = std::numeric_limits<std::uint8_t>::digits;
inline constexpr int kMinBitColumns = 3;

struct Waveform {
    std::string high;
    std::string low;
};

[[nodiscard]] Waveform Trace(Channel channel, int width);
[[nodiscard]] int      BitStart(int bit_index, int width);

}  // namespace cpptui::demo
