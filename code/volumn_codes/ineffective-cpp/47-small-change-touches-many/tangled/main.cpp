#include "modules_impl.h"
int main() {
    User u{"a", "a@b.com"};
    return register_user(u) && domain_of(u) == "b.com" ? 0 : 1;
}
