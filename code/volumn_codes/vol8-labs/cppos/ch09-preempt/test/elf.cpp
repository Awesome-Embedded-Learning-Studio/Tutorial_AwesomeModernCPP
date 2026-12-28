/** @brief Check ELF64 records against the host's ELF definitions and an unaligned image. */
#include "kernel/process/elf.hpp"

#include <elf.h>
#include <stddef.h>
#include <stdint.h>

#include <cstring>

#include "kernel/memory/page_config.h"
#include "kernel/process/process_config.h"
#include "test/check.hpp"

namespace {

constexpr size_t    kTextOffset   = memory::kPageSize;
constexpr size_t    kTextSize     = sizeof(uint32_t);
constexpr size_t    kSize         = kTextOffset + memory::kPageSize;
constexpr uintptr_t kText         = memory::kImageBegin;
constexpr uintptr_t kData         = memory::kImageEnd - memory::kPageSize;
constexpr uintptr_t kEntry        = kText + sizeof(uint16_t);
constexpr size_t    kProgramCount = 2;
constexpr size_t    kTableEnd     = sizeof(Elf64_Ehdr) + (kProgramCount * sizeof(Elf64_Phdr));

bool rejected(Image image) {
    Executable output{};
    output.entry               = UINTPTR_MAX;
    output.count               = process::kMaxSegments;
    output.segments[0].address = UINTPTR_MAX;
    return !ParseElf(image, output) && output.entry == UINTPTR_MAX &&
           output.count == process::kMaxSegments && output.segments[0].address == UINTPTR_MAX;
}

Elf64_Phdr load(uintptr_t address, uint32_t flags, size_t size) {
    return {
        .p_type   = PT_LOAD,
        .p_flags  = flags,
        .p_offset = size == 0 ? kSize : kTextOffset,
        .p_vaddr  = address,
        .p_paddr  = 0,
        .p_filesz = size,
        .p_memsz  = memory::kPageSize,
        .p_align  = memory::kPageSize,
    };
}

/** @brief   Serialize at an odd address, even for malformed headers. */
struct Fixture {
    Elf64_Ehdr header{};
    Elf64_Phdr programs[process::kMaxSegments + 1]{};
    alignas(Elf64_Ehdr) unsigned char storage[kSize + 1]{};

    Fixture() {
        std::memcpy(header.e_ident, ELFMAG, SELFMAG);
        header.e_ident[EI_CLASS]   = ELFCLASS64;
        header.e_ident[EI_DATA]    = ELFDATA2LSB;
        header.e_ident[EI_VERSION] = EV_CURRENT;
        header.e_type              = ET_EXEC;
        header.e_machine           = EM_RISCV;
        header.e_version           = EV_CURRENT;
        header.e_entry             = kEntry;
        header.e_phoff             = sizeof(header);
        header.e_ehsize            = sizeof(header);
        header.e_phentsize         = sizeof(Elf64_Phdr);
        header.e_phnum             = kProgramCount;
        programs[0]                = load(kText, PF_R | PF_X, kTextSize);
        programs[1]                = load(kData, PF_R | PF_W, 0);
    }

    Image image() {
        auto* data = storage + 1;
        std::memcpy(data, &header, sizeof(header));
        std::memcpy(data + sizeof(header), programs, sizeof(programs));
        return {.data = data, .size = kSize};
    }

    template <typename Field>
    bool rejects(Field& field, uint64_t value) {
        const Field kOriginal = field;
        field                 = static_cast<Field>(value);
        const bool kRejected  = rejected(image());
        field                 = kOriginal;
        return kRejected;
    }
};

void check_header() {
    Fixture     sample;
    const Image kImage = sample.image();
    Executable  output{};
    Check(ParseElf(kImage, output));
    Check(output.count == kProgramCount && output.entry == kEntry);
    const auto& text = output.segments[0];
    const auto& data = output.segments[1];
    Check(text.address == kText && text.memory_size == memory::kPageSize && text.executable &&
          !text.writable);
    Check(text.bytes.data == kImage.data + kTextOffset && text.bytes.size == kTextSize);
    Check(data.address == kData && data.writable && !data.executable && data.bytes.size == 0);
    Check(rejected({.data = nullptr, .size = kSize}));
    for (size_t i = 0; i < kTableEnd; ++i) {
        Check(rejected({.data = kImage.data, .size = i}));
    }
    Check(rejected({.data = kImage.data, .size = kTextOffset + kTextSize - 1}));
    auto& header = sample.header;
    Check(sample.rejects(header.e_ident[EI_MAG0], 0));
    Check(sample.rejects(header.e_ident[EI_CLASS], ELFCLASS32));
    Check(sample.rejects(header.e_ident[EI_DATA], ELFDATA2MSB));
    Check(sample.rejects(header.e_ident[EI_VERSION], EV_NONE));
    Check(sample.rejects(header.e_type, ET_DYN));
    Check(sample.rejects(header.e_machine, EM_X86_64));
    Check(sample.rejects(header.e_version, EV_NONE));
    Check(sample.rejects(header.e_ehsize, sizeof(header) - 1));
    Check(sample.rejects(header.e_phentsize, sizeof(Elf64_Phdr) - 1));
    Check(sample.rejects(header.e_phnum, 0));
    Check(sample.rejects(header.e_phnum, PN_XNUM));
    Check(sample.rejects(header.e_phoff, sizeof(header) - 1));
    Check(sample.rejects(header.e_phoff, kSize - (kProgramCount * sizeof(Elf64_Phdr)) + 1));
    Check(sample.rejects(header.e_phoff, UINT64_MAX - sizeof(Elf64_Phdr) + 1));
}

void check_segments() {
    Fixture sample;
    auto&   text = sample.programs[0];
    auto&   data = sample.programs[1];
    Check(sample.rejects(data.p_type, PT_DYNAMIC));
    Check(sample.rejects(data.p_type, PT_INTERP));
    Check(sample.rejects(text.p_flags, PF_X));
    Check(sample.rejects(data.p_flags, PF_R | PF_W | PF_X));
    Check(sample.rejects(data.p_flags, 0));
    Check(sample.rejects(text.p_offset, UINT64_MAX - (kTextSize / 2)));
    Check(sample.rejects(text.p_offset, kSize));
    Check(sample.rejects(text.p_offset, kTextOffset + 1));
    Check(sample.rejects(text.p_align, memory::kPageSize - 1));
    Check(sample.rejects(text.p_filesz, UINT64_MAX));
    Check(sample.rejects(text.p_memsz, 0));
    Check(sample.rejects(text.p_memsz, kTextSize - 1));
    Check(sample.rejects(data.p_memsz, UINT64_MAX));
    Check(sample.rejects(data.p_memsz, memory::kPageSize + 1));
    Check(sample.rejects(data.p_vaddr, kText - memory::kPageSize));
    Check(sample.rejects(data.p_vaddr, memory::kImageEnd));
    Check(sample.rejects(data.p_vaddr, UINT64_MAX - memory::kPageSize + 1));
    Check(sample.rejects(data.p_vaddr, kText + (2 * memory::kPageSize) + 1));
    Check(sample.rejects(data.p_vaddr, kText));
    Check(sample.rejects(sample.header.e_entry, kText + kTextSize));
    Check(sample.rejects(sample.header.e_entry, kText + 1));
    Check(sample.rejects(sample.header.e_entry, kData));
}

void check_overlap() {
    Fixture        sample;
    Executable     output{};
    constexpr auto kNext = kText + memory::kPageSize;
    auto&          text  = sample.programs[0];
    auto&          data  = sample.programs[1];
    data                 = load(kNext, PF_R, memory::kPageSize);
    Check(ParseElf(sample.image(), output) && !output.segments[1].writable);
    Check(sample.rejects(sample.header.e_entry, kNext));
    sample.header.e_entry = kText;
    Check(sample.rejects(text.p_memsz, memory::kPageSize + 1));
    text                  = load(kNext, PF_R | PF_X, kTextSize);
    data                  = load(kText, PF_R | PF_W, 0);
    sample.header.e_entry = kNext;
    Check(ParseElf(sample.image(), output));
    Check(sample.rejects(data.p_memsz, memory::kPageSize + 1));
}

void check_segment_limit() {
    Fixture    sample;
    Executable output{};
    for (size_t i = 1; i <= process::kMaxSegments; ++i) {
        sample.programs[i] = load(kText + (i * memory::kPageSize), PF_R | PF_W, 0);
    }
    sample.header.e_phnum = process::kMaxSegments + 1;
    Check(rejected(sample.image()));
    sample.programs[process::kMaxSegments].p_memsz = 0;
    Check(ParseElf(sample.image(), output) && output.count == process::kMaxSegments);
}

}  // namespace

int main() {
    check_header();
    check_segments();
    check_overlap();
    check_segment_limit();
}
