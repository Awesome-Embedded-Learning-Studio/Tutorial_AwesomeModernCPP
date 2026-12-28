/** @brief The directory borrows image bytes and preserves insertion order. */
#include "kernel/fs/ramfs.hpp"

#include <string>
#include <string_view>

#include "kernel/fs/fs_config.h"
#include "kernel/process/elf.hpp"
#include "test/check.hpp"

int main() {
    RamFs                   files;
    constexpr unsigned char kCode[] = {'E', 'L', 'F'};
    const Image             kImage{.data = kCode, .size = sizeof(kCode)};
    Check(files.find("hello").data == nullptr);
    Check(!files.mount("", kImage) && !files.mount("../bad", kImage));
    Check(!files.mount("bad", {}));
    const std::string kLongName(fs::kNameSize, 'x');
    Check(!files.mount(kLongName.c_str(), kImage));
    Check(files.mount("hello", kImage) && files.mount("ps", kImage));
    Check(!files.mount("hello", kImage));
    Check(files.find("hello").data == kCode && files.find("ps").size == sizeof(kCode));
    constexpr std::string_view kExpected = "hello ps";
    char                       listing[fs::kListCapacity]{};
    Check(files.list(listing, kExpected.size() - 1) == -1 && listing[0] == 0);
    Check(files.list(listing, sizeof(listing)) == static_cast<int>(kExpected.size()));
    Check(std::string_view{listing} == kExpected);
}
