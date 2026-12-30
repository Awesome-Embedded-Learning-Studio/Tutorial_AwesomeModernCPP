#include "config.h"

int main() {
    Config cfg;
    cfg.name = "app";
    return cfg.timeout == 30 && cfg.name == "app" ? 0 : 1;
}
