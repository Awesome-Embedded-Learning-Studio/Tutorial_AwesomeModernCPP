#include "doc.h"
#include <cstdio>

int main() {
    Document d;
    d.add(std::make_shared<Text>("hello"));
    struct Printer : Visitor {
        void visit(Text& t) override { std::printf("%s\n", t.text.c_str()); }
        void visit(Image&) override {}
    } p;
    d.accept(p);
    return 0;
}
