#include "disk_storage.h"
#include <map>

static std::map<std::string, std::string> fake_disk;

void DiskStorage::put(const std::string& k, const std::string& v) {
    fake_disk[k] = v;
}
std::string DiskStorage::get(const std::string& k) {
    return fake_disk.count(k) ? fake_disk[k] : "";
}
