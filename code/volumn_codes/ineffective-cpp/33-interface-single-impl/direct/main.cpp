#include "disk_storage.h"

int main() {
    DiskStorage d;
    d.put("a", "1");
    return d.get("a") == "1" ? 0 : 1;
}
