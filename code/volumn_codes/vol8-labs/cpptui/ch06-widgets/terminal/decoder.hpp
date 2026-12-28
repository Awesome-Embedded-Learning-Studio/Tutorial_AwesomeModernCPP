#pragma once
#include <optional>
#include <string>

#include "../base/utf8.hpp"

namespace tui {
class Decoder {
    std::string bytes_;

public:
    void push(std::string_view input) { bytes_.append(input); }
    bool pending() const { return !bytes_.empty(); }

    std::optional<std::string> pop(bool expired = false) {
        if (bytes_.empty())
            return {};
        auto take = [&](std::size_t n) {
            auto part = bytes_.substr(0, n);
            bytes_.erase(0, n);
            return part;
        };
        auto first = static_cast<unsigned char>(bytes_[0]);
        if (first == 27) {
            if (bytes_.size() == 1 && !expired)
                return {};
            if (bytes_.size() > 1 && bytes_[1] == '[') {
                for (std::size_t i = 2; i < bytes_.size(); ++i) {
                    if (bytes_[i] < ' ')
                        return take(i);
                    if (bytes_[i] >= '@' && bytes_[i] <= '~')
                        return take(i + 1);
                }
                if (!expired && bytes_.size() < 40)
                    return {};
                return take(bytes_.size());
            }
            return take(1);
        }
        std::size_t need = first < 0xc2 || first > 0xf4 ? 1
                           : first < 0xe0               ? 2
                           : first < 0xf0               ? 3
                                                        : 4;
        if (bytes_.size() < need && !expired) {
            std::size_t i = 1;
            while (i < bytes_.size() && (bytes_[i] & 0xc0) == 0x80)
                ++i;
            if (i == bytes_.size())
                return {};
        }
        auto rune = decode(bytes_);
        auto part = take(rune.bytes);
        return rune.value == 0xfffd ? "\ufffd" : part;
    }
};
}  // namespace tui
