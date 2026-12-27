#include "waveform.hpp"

#include <stdexcept>

namespace cpptui::demo {
namespace {

bool level(Channel channel, int bit, bool second_half) {
    switch (channel.signal) {
    case Signal::kClock:
        return second_half;
    case Signal::kData:
        return (channel.sample & (1U << static_cast<unsigned>(kSampleBits - 1 - bit))) != 0U;
    case Signal::kSelect:
        return false;
    }
    return false;
}

void append_column(Waveform& wave, bool before, bool after) {
    if (before != after) {
        wave.high += after ? "┌" : "┐";
        wave.low += after ? "┘" : "└";
    } else {
        wave.high += after ? "─" : " ";
        wave.low += after ? " " : "─";
    }
}

}  // namespace

int BitStart(int bit_index, int width) {
    // Scale every boundary, distributing leftover columns across the entire byte.
    return static_cast<int>((static_cast<long long>(width) * bit_index) / kSampleBits);
}

Waveform Trace(Channel channel, int width) {
    if (width < kMinBitColumns * kSampleBits) {
        throw std::invalid_argument("Insufficient columns for an SPI byte");
    }
    Waveform wave;
    bool     previous = channel.signal == Signal::kSelect;
    for (int bit = 0; bit < kSampleBits; ++bit) {
        const int kStart  = BitStart(bit, width);
        const int kEnd    = BitStart(bit + 1, width);
        const int kMiddle = kStart + ((kEnd - kStart) / 2);
        for (int column = kStart; column < kEnd; ++column) {
            const bool kHigh = level(channel, bit, column >= kMiddle);
            append_column(wave, previous, kHigh);
            previous = kHigh;
        }
    }
    append_column(wave, previous, channel.signal == Signal::kSelect);
    return wave;
}

}  // namespace cpptui::demo
