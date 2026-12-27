/** @file line.hpp
 *  @brief Command argument splitting, independent of system calls. */
#pragma once

#include <stddef.h>

#include "kernel/fs/fs_config.h"
#include "user/runtime/line_config.h"

/** @brief The argument tail borrows storage from the input line. */
class Command {
public:
    /** @brief Preserve internal spaces and reject oversized fields instead of truncating. */
    [[nodiscard]] bool parse(const char* text) {
        while (*text == ' ') {
            ++text;
        }
        size_t size = 0;
        while (*text != '\0' && *text != ' ') {
            if (size == shell::kNameLimit) {
                return false;
            }
            name_[size++] = *text++;
        }
        name_[size] = '\0';
        while (*text == ' ') {
            ++text;
        }
        args_ = text;
        for (args_size_ = 0; args_size_ <= shell::kArgsLimit; ++args_size_) {
            if (text[args_size_] == '\0') {
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] bool matches(const char* word) const {
        size_t index = 0;
        while (name_[index] != '\0' && name_[index] == word[index]) {
            ++index;
        }
        return name_[index] == word[index];
    }

    [[nodiscard]] const char* name() const { return name_; }
    [[nodiscard]] bool        empty() const { return name_[0] == '\0'; }
    [[nodiscard]] const char* args() const { return args_; }
    [[nodiscard]] size_t      args_size() const { return args_size_; }

private:
    char        name_[fs::kNameSize]{};
    const char* args_      = "";
    size_t      args_size_ = 0;
};
