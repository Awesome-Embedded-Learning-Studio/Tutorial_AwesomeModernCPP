/** @brief Exercise borrowed images, file limits and non-destructive failures. */
#include "kernel/fs/ramfs.hpp"

#include <stddef.h>
#include <stdint.h>

#include <cstring>
#include <string>
#include <string_view>

#include "kernel/fs/fs_config.h"
#include "kernel/process/elf.hpp"
#include "test/check.hpp"

namespace {

constexpr unsigned char kProgram[fs::kFileSize + 1] = {0x7f, 'E', 'L', 'F', 0, 0xff};
constexpr Image         kImage{.data = kProgram, .size = sizeof(kProgram)};
constexpr char          kSentinel = '!';

void check_invalid_input() {
    RamFs files;
    char  buffer[fs::kFileSize]{};
    Check(files.list(nullptr, 0) == 0);
    Check(files.read("missing", buffer, sizeof(buffer)) == -1);
    Check(files.find("missing").data == nullptr);
    const std::string kLongName(fs::kNameSize, 'x');
    const char*       invalid[] = {
        nullptr,     "",   ".",     "..",   "a/b",  "a\\b",
        "two words", "\n", "a\x7f", "\x80", "\xff", kLongName.c_str(),
    };
    for (const char* name : invalid) {
        Check(!files.mount(name, kImage));
        Check(files.write(name, "x", 1) == -1);
        Check(files.read(name, buffer, sizeof(buffer)) == -1);
        Check(files.find(name).data == nullptr);
    }
    Check(!files.mount("sh", {.data = nullptr, .size = 1}));
    Check(!files.mount("sh", {.data = kProgram, .size = 0}));
    Check(!files.mount("sh", {.data = kProgram, .size = SIZE_MAX}));
    Check(files.write("bad", nullptr, 1) == -1);
    Check(files.write("bad", "x", SIZE_MAX) == -1);
    Check(files.list(nullptr, 0) == 0);
}

void check_mounted_image() {
    RamFs files;
    char  buffer[kImage.size + 1]{};
    Check(files.mount("sh", kImage));
    Check(!files.mount("sh", kImage));
    Check(files.write("sh", "x", 1) == -1);
    Check(files.write("sh", nullptr, 0) == -1);
    const auto kFound = files.find("sh");
    Check(kFound.data == kProgram && kFound.size == kImage.size);
    Check(files.read("sh", nullptr, kImage.size) == -1);
    Check(files.read("sh", buffer, kImage.size - 1) == -1 && buffer[0] == 0);
    buffer[kImage.size] = kSentinel;
    Check(files.read("sh", buffer, kImage.size) == static_cast<int>(kImage.size));
    Check(std::memcmp(buffer, kProgram, kImage.size) == 0 && buffer[kImage.size] == kSentinel);
}

void check_writes() {
    RamFs files;
    char  buffer[fs::kFileSize + 1]{};
    Check(files.mount("sh", kImage));
    Check(files.write("s", nullptr, 0) == 0);
    Check(files.find("s").data != nullptr && files.find("s").size == 0);
    Check(files.read("s", nullptr, 0) == 0);
    Check(!files.mount("s", kImage));
    constexpr char   kPayload[] = "x\0y";
    constexpr size_t kLength    = sizeof(kPayload) - 1;
    Check(files.write("shell", "abc", kLength) == static_cast<int>(kLength));
    Check(files.write("s", kPayload, kLength) == static_cast<int>(kLength));
    Check(files.write("s", nullptr, 1) == -1);
    Check(files.write("s", buffer, sizeof(buffer)) == -1);
    buffer[0]       = kSentinel;
    buffer[kLength] = kSentinel;
    Check(files.read("s", buffer, kLength - 1) == -1 && buffer[0] == kSentinel);
    Check(files.read("s", buffer, kLength) == static_cast<int>(kLength));
    Check(std::memcmp(buffer, kPayload, kLength) == 0 && buffer[kLength] == kSentinel);
    Check(files.read("shell", buffer, kLength) == static_cast<int>(kLength));
    Check(std::string_view(buffer, kLength) == "abc" && buffer[kLength] == kSentinel);
    Check(files.write("shell", "z", 1) == 1);
    Check(files.read("shell", buffer, kLength) == 1 && std::string_view(buffer, kLength) == "zbc");
    Check(files.write("shell", nullptr, 0) == 0);
    Check(files.read("shell", buffer, 0) == 0 && buffer[0] == 'z');

    constexpr std::string_view kListing = "sh s shell";
    buffer[kListing.size()]             = kSentinel;
    Check(files.list(nullptr, kListing.size()) == -1);
    Check(files.list(buffer, kListing.size() - 1) == -1 && buffer[0] == 'z');
    Check(files.list(buffer, kListing.size()) == static_cast<int>(kListing.size()));
    Check(std::string_view(buffer, kListing.size()) == kListing &&
          buffer[kListing.size()] == kSentinel);
}

void check_capacity() {
    RamFs            files;
    constexpr size_t kEntries     = fs::kFiles + fs::kMounts;
    constexpr size_t kListingSize = fs::kListCapacity - 1;
    std::string      name(fs::kNameSize - 1, 'x');
    std::string      expected;
    char             buffer[fs::kFileSize]{};
    for (size_t i = 0; i < kEntries; ++i) {
        name.front() = static_cast<char>('A' + i);
        if (!expected.empty()) {
            expected += ' ';
        }
        expected += name;
        if (i < fs::kFiles) {
            buffer[sizeof(buffer) - 1] = name.front();
            Check(files.write(name.c_str(), buffer, sizeof(buffer)) ==
                  static_cast<int>(sizeof(buffer)));
        } else {
            Check(files.mount(name.c_str(), kImage));
        }
    }
    Check(files.write("overflow", buffer, 1) == -1);
    Check(!files.mount("overflow", kImage));
    Check(files.find("overflow").data == nullptr);
    char listing[fs::kListCapacity]{};
    Check(files.list(listing, kListingSize - 1) == -1 && listing[0] == 0);
    listing[kListingSize] = kSentinel;
    Check(files.list(listing, kListingSize) == static_cast<int>(kListingSize));
    Check(std::string_view(listing, kListingSize) == expected &&
          listing[kListingSize] == kSentinel);
    for (size_t i = 0; i < kEntries; ++i) {
        name.front()       = static_cast<char>('A' + i);
        const Image kFound = files.find(name.c_str());
        if (i < fs::kFiles) {
            Check(kFound.data != nullptr && kFound.size == fs::kFileSize);
            Check(kFound.data[kFound.size - 1] == static_cast<unsigned char>(name.front()));
        } else {
            Check(kFound.data == kProgram);
        }
    }
    name.front() = 'A';
    Check(files.write(name.c_str(), "ok", 2) == 2);
    Check(files.read(name.c_str(), buffer, 2) == 2 && std::string_view(buffer, 2) == "ok");
}

}  // namespace

int main() {
    check_invalid_input();
    check_mounted_image();
    check_writes();
    check_capacity();
}
