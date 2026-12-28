/**
 * @file    elf.cpp
 * @brief   Check the ELF header and the file and page ranges of each load.
 */

#include "kernel/process/elf.hpp"

#include <stddef.h>
#include <stdint.h>

#include <bit>

#include "base/bytes.hpp"
#include "kernel/memory/page_config.h"
#include "kernel/process/process_config.h"

namespace {

constexpr uint32_t kElfMagic             = 0x464c457f;
constexpr uint8_t  kElf64                = 2;
constexpr uint8_t  kLittleEndian         = 1;
constexpr uint8_t  kCurrentVersion       = 1;
constexpr uint16_t kExecutable           = 2;
constexpr uint16_t kRiscV                = 243;
constexpr uint16_t kExtendedCount        = UINT16_MAX;
constexpr size_t   kInstructionAlignment = 2;

/** @brief   ELF64 records are copied to aligned locals before field access. */
struct Header {
    uint32_t magic;
    uint8_t  file_class;
    uint8_t  encoding;
    uint8_t  ident_version;
    uint8_t  os_abi;
    uint8_t  abi_version;
    uint8_t  padding[7];
    uint16_t type;
    uint16_t machine;
    uint32_t version;
    uint64_t entry;
    uint64_t program_offset;
    uint64_t section_offset;
    uint32_t flags;
    uint16_t header_size;
    uint16_t program_size;
    uint16_t program_count;
    uint16_t section_size;
    uint16_t section_count;
    uint16_t string_index;
};

constexpr uint32_t kLoad        = 1;
constexpr uint32_t kDynamic     = 2;
constexpr uint32_t kInterpreter = 3;
constexpr uint32_t kExecute     = 1;
constexpr uint32_t kWrite       = 2;
constexpr uint32_t kRead        = 4;

struct ProgramHeader {
    uint32_t type;
    uint32_t flags;
    uint64_t offset;
    uint64_t address;
    uint64_t physical_address;
    uint64_t file_size;
    uint64_t memory_size;
    uint64_t alignment;
};

static_assert(std::endian::native == std::endian::little);
static_assert(sizeof(Header) == 64 && offsetof(Header, entry) == 24 &&
              offsetof(Header, program_count) == 56);
static_assert(sizeof(ProgramHeader) == 56 && offsetof(ProgramHeader, address) == 16 &&
              offsetof(ProgramHeader, alignment) == 48);

bool valid_header(const Header& header, size_t size) {
    return header.magic == kElfMagic && header.file_class == kElf64 &&
           header.encoding == kLittleEndian && header.ident_version == kCurrentVersion &&
           header.type == kExecutable && header.machine == kRiscV &&
           header.version == kCurrentVersion && header.header_size == sizeof(Header) &&
           header.program_size == sizeof(ProgramHeader) &&
           header.entry % kInstructionAlignment == 0 && header.program_count != kExtendedCount &&
           header.program_offset >= sizeof(Header) && header.program_offset <= size &&
           header.program_count <= (size - header.program_offset) / sizeof(ProgramHeader);
}

/** @brief   Aligned starts imply that any shared page overlaps in bytes as well. */
bool add_load(Image image, const ProgramHeader& program, Executable& plan) {
    if (program.file_size > program.memory_size) {
        return false;
    }
    if (program.memory_size == 0) {
        return true;
    }
    const auto kAddress = program.address;
    if (plan.count == process::kMaxSegments || program.offset > image.size ||
        program.file_size > image.size - program.offset || kAddress < memory::kImageBegin ||
        kAddress >= memory::kImageEnd || program.memory_size > memory::kImageEnd - kAddress ||
        kAddress % memory::kPageSize != 0) {
        return false;
    }
    const auto kAlign = program.alignment;
    if (kAlign > 1 &&
        (!std::has_single_bit(kAlign) || kAddress % kAlign != program.offset % kAlign)) {
        return false;
    }
    const bool kWritable   = (program.flags & kWrite) != 0;
    const bool kCanExecute = (program.flags & kExecute) != 0;
    if ((program.flags & kRead) == 0 || (kWritable && kCanExecute)) {
        return false;
    }
    for (size_t i = 0; i < plan.count; ++i) {
        const auto& previous = plan.segments[i];
        if (kAddress < previous.address + previous.memory_size &&
            previous.address < kAddress + program.memory_size) {
            return false;
        }
    }
    plan.segments[plan.count++] = {
        .address     = kAddress,
        .memory_size = program.memory_size,
        .bytes       = {.data = image.data + program.offset, .size = program.file_size},
        .writable    = kWritable,
        .executable  = kCanExecute,
    };
    return true;
}

}  // namespace

bool ParseElf(Image image, Executable& output) {
    if (image.data == nullptr || image.size < sizeof(Header)) {
        return false;
    }
    Header header{};
    CopyBytes(&header, image.data, sizeof(header));
    if (!valid_header(header, image.size)) {
        return false;
    }
    Executable plan{};
    plan.entry        = header.entry;
    const auto* table = image.data + header.program_offset;
    for (size_t i = 0; i < header.program_count; ++i) {
        ProgramHeader program{};
        CopyBytes(&program, table + (i * sizeof(program)), sizeof(program));
        if (program.type == kDynamic || program.type == kInterpreter) {
            return false;
        }
        if (program.type == kLoad && !add_load(image, program, plan)) {
            return false;
        }
    }
    for (size_t i = 0; i < plan.count; ++i) {
        const auto& segment = plan.segments[i];
        if (segment.executable && plan.entry >= segment.address &&
            plan.entry - segment.address < segment.bytes.size) {
            output = plan;
            return true;
        }
    }
    return false;
}
