/**
 * @file    ramfs.cpp
 * @brief   Validate names and capacities before changing files or buffers.
 */

#include "kernel/fs/ramfs.hpp"

#include <stddef.h>
#include <stdint.h>

#include "kernel/fs/fs_config.h"
#include "kernel/process/elf.hpp"

bool RamFs::valid_name(const char* name) {
    if (name == nullptr || name[0] == '\0') {
        return false;
    }
    if (name[0] == '.' && (name[1] == '\0' || (name[1] == '.' && name[2] == '\0'))) {
        return false;
    }
    for (size_t i = 0; name[i] != '\0'; ++i) {
        const auto kByte = static_cast<unsigned char>(name[i]);
        if (i >= fs::kNameSize - 1 || kByte < '!' || kByte > '~' || kByte == '/' || kByte == '\\') {
            return false;
        }
    }
    return true;
}

size_t RamFs::index_of(const char* name) const {
    for (size_t i = 0; i < count_; ++i) {
        const char* stored = entries_[i].name;
        size_t      j      = 0;
        while (stored[j] != '\0' && stored[j] == name[j]) {
            ++j;
        }
        if (stored[j] == name[j]) {
            return i;
        }
    }
    return count_;
}

RamFs::Entry& RamFs::append(const char* name) {
    auto&  entry = entries_[count_++];
    size_t i     = 0;
    while (name[i] != '\0') {
        entry.name[i] = name[i];
        ++i;
    }
    entry.name[i] = '\0';
    listing_size_ += i + (count_ > 1 ? 1 : 0);
    return entry;
}

bool RamFs::mount(const char* name, Image image) {
    if (!valid_name(name) || image.data == nullptr || image.size == 0 || image.size > INT32_MAX ||
        count_ == fs::kMounts || index_of(name) != count_) {
        return false;
    }
    append(name).image = image;
    return true;
}

Image RamFs::find(const char* name) const {
    const auto kIndex = valid_name(name) ? index_of(name) : count_;
    return kIndex == count_ ? Image{} : entries_[kIndex].image;
}

int RamFs::list(char* data, size_t capacity) const {
    if (capacity < listing_size_ || (count_ != 0 && data == nullptr)) {
        return -1;
    }
    size_t written = 0;
    for (size_t i = 0; i < count_; ++i) {
        if (i != 0) {
            data[written++] = ' ';
        }
        for (const char* name = entries_[i].name; *name != '\0'; ++name) {
            data[written++] = *name;
        }
    }
    return static_cast<int>(written);
}
