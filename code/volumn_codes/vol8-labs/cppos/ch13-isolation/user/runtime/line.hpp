/** @file line.hpp
 *  @brief Shell input editing and argument splitting, independent of system calls. */
#pragma once

#include <stddef.h>
#include <stdint.h>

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

enum class Edit : uint8_t {
    kNone,
    kEcho,
    kErase,
    kReady,
    kOverflow,
};

/** @brief Once the line overflows, discard everything through the next newline. */
class Line {
public:
    Edit push(char byte) {
        const bool kSkip = after_cr_ && byte == '\n';
        after_cr_        = byte == '\r';
        if (kSkip) {
            return Edit::kNone;
        }
        if (byte == '\r' || byte == '\n') {
            const Edit kResult = overflow_ ? Edit::kOverflow : Edit::kReady;
            text_[size_]       = '\0';
            size_              = 0;
            overflow_          = false;
            return kResult;
        }
        if (overflow_) {
            return Edit::kNone;
        }
        if ((byte == '\b' || byte == shell::kDelete) && size_ > 0) {
            --size_;
            return Edit::kErase;
        }
        if (byte < ' ' || byte > '~') {
            return Edit::kNone;
        }
        if (size_ == shell::kLineLimit) {
            overflow_ = true;
            return Edit::kNone;
        }
        text_[size_++] = byte;
        return Edit::kEcho;
    }

    /** @brief Valid from kReady until the next input byte. */
    [[nodiscard]] const char* text() const { return text_; }

private:
    char   text_[shell::kLineLimit + 1]{};
    size_t size_     = 0;
    bool   overflow_ = false;
    bool   after_cr_ = false;
};
