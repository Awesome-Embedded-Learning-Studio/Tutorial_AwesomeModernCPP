#pragma once

#include "kernel/fs/ramfs.hpp"
#include "kernel/process/process.hpp"

void ShowTasks(const Processes& tasks);
long ListFiles(const RamFs& files);
long TransferFile(RamFs& files, const Process& caller);
