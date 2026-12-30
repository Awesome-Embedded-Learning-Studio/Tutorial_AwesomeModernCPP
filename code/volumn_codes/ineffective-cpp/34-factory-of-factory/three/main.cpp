#include "factories.h"

int main() {
    auto cfg = RegistryFactory::get().config().create("app");
    return cfg->timeout == 30 && cfg->name == "app" ? 0 : 1;
}
