#include "file.h"

int main() {
    open("a.txt", OpenMode::read);
    open("b.txt", OpenMode::write);
    open("c.txt", OpenMode::append | OpenMode::write);
    open("d.bin", OpenMode::read | OpenMode::binary);
    open("e.txt", OpenMode::read | OpenMode::write | OpenMode::truncate);
    open("f.txt", OpenMode::write | OpenMode::truncate | OpenMode::exclusive);
    open("g.txt", OpenMode::read);
    open("h.txt", OpenMode::write | OpenMode::truncate);
    open("i.bin", OpenMode::write | OpenMode::binary);
    open("j.txt", OpenMode::read | OpenMode::write);
    open("k.bin", OpenMode::read | OpenMode::binary);
    open("l.txt", OpenMode::write | OpenMode::append);
    return 0;
}
