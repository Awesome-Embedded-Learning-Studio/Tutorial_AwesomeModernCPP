/** @file console.hpp
 *  @brief Supervisor console and fatal checks for the single-hart virt machine. */
#pragma once

#include <stdint.h>

void              Put(char byte);
void              Print(const char* text);
void              Decimal(uint64_t number);
void              Require(bool condition, const char* message);
[[noreturn]] void Shutdown();

long ReadConsole();
