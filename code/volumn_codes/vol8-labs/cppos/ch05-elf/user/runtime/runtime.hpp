/** @file runtime.hpp
 *  @brief User calls shared by the statically linked programs. */
#pragma once

/** @brief The kernel passes only the argument tail, without the program name. */
int Main(const char* args);

[[noreturn]] void Exit(int code);
