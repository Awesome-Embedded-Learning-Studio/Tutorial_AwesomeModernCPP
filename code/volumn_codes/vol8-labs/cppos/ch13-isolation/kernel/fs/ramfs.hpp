/**
 * @file    ramfs.hpp
 * @brief   A flat directory of read-only images and writable RAM files.
 */

#pragma once

#include <stddef.h>

#include "kernel/fs/fs_config.h"
#include "kernel/process/elf.hpp"

/**
 * @brief   A single directory with separate quotas for images and writable files.
 * @note    Names use graphic ASCII bytes, excluding path separators,
 *          the single dot and the double dot. Byte counts exclude terminators.
 */
class RamFs {
public:
    /** @brief   Borrow a nonempty, immutable image for the filesystem lifetime. */
    [[nodiscard]] bool mount(const char* name, Image image);

    /** @brief   Return a borrowed view or a null pointer if absent. */
    [[nodiscard]] Image find(const char* name) const;

    /** @brief   Create or replace a file, returning the byte count or -1. */
    [[nodiscard]] int write(const char* name, const char* data, size_t size);

    /** @brief   Copy a whole file or return -1 without touching the buffer. */
    [[nodiscard]] int read(const char* name, char* data, size_t capacity) const;

    /** @brief   List names in creation order, separated by spaces, or return -1. */
    [[nodiscard]] int list(char* data, size_t capacity) const;

private:
    struct Entry {
        char                 name[fs::kNameSize];
        size_t               size;
        const unsigned char* external;
        size_t               slot;
    };

    [[nodiscard]] static bool valid_name(const char* name);
    [[nodiscard]] size_t      index_of(const char* name) const;
    Entry&                    append(const char* name);

    Entry         entries_[fs::kMounts + fs::kFiles]{};
    unsigned char storage_[fs::kFiles][fs::kFileSize]{};
    size_t        count_        = 0;
    size_t        used_         = 0;
    size_t        listing_size_ = 0;
};
