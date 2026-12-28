/** @file runtime.hpp
 *  @brief User calls shared by the statically linked programs. */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <span>

/** @brief The kernel passes only the argument tail, without the program name. */
int Main(const char* args);

long              Write(const char* data, size_t size);
long              Read();
[[noreturn]] void Exit(int code);
long              GetPid();
long              Spawn(const char* name, const char* args = "");
long              Wait(long pid);
long              Ps();
long              Mem();
long              List();
long              Load(const char* name, std::span<char> output);
long              Save(const char* name, const char* data, size_t size);
long              Yield();

/** @brief Raw addresses allow boundary checks without constructing invalid C++ pointers. */
long WriteAddress(uintptr_t address, size_t size);
long LoadAddress(const char* name, uintptr_t address, size_t capacity);

/** @brief Write a NUL-terminated message without the terminator. */
void Print(const char* text);
