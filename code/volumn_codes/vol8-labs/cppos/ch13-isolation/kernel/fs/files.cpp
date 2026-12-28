#include "kernel/fs/files.hpp"

#include <stddef.h>

#include "kernel/abi/syscall.hpp"
#include "kernel/drivers/console.hpp"
#include "kernel/fs/fs_config.h"
#include "kernel/fs/ramfs.hpp"
#include "kernel/process/process.hpp"

void ShowTasks(const Processes& tasks) {
    constexpr const char* kStates[] = {"free", "ready", "running", "waiting", "zombie", "reading"};
    Print("pid state name\n");
    for (const auto& process : tasks.entries()) {
        if (process.state != State::kFree) {
            Decimal(process.pid);
            Put(' ');
            Print(kStates[static_cast<size_t>(process.state)]);
            Put(' ');
            Print(process.name);
            Put('\n');
        }
    }
}

long ListFiles(const RamFs& files) {
    char      data[fs::kListCapacity];
    const int kSize = files.list(data, sizeof(data) - 1);
    if (kSize < 0) {
        return -1;
    }
    data[kSize] = '\0';
    Print(data);
    Put('\n');
    return 0;
}

long TransferFile(RamFs& files, const Process& caller) {
    char         name[fs::kNameSize];
    char         data[fs::kFileSize];
    const auto&  args  = caller.context.args;
    const size_t kSize = args.third;
    if (kSize > sizeof(data) || !caller.space.string(name, args.first, sizeof(name))) {
        return -1;
    }
    if (args.call == Call::kSave) {
        return caller.space.read(data, args.second, kSize) ? files.write(name, data, kSize) : -1;
    }
    const int kRead = files.read(name, data, kSize);
    return kRead >= 0 && caller.space.write(args.second, data, kRead) ? kRead : -1;
}
