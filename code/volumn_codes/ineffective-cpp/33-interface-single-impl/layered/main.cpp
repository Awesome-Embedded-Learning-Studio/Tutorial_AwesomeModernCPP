#include "disk_storage.h"
#include "facade.h"

int main() {
    DiskStorage d;
    Service s(d);
    Facade f(s);
    f.put("a", "1");
    return f.get("a") == "1" ? 0 : 1;
}
