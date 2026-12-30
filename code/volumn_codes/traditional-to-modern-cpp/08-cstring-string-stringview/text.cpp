#include <iostream>
#include <string>
#include <string_view>

int main() {
    char source[] = "green";
    std::string copy(source);
    std::string_view view(source);
    std::string_view part = view.substr(1, 3);
    source[0] = 'G';
    std::cout << "C++: size=" << view.size() << " source=" << source << " view=" << view
              << " string=" << copy << '\n';
    std::cout << "part=" << part << " c_string=" << part.data() << '\n';

    std::string owner("green");
    std::string_view live = owner;
    owner[0] = 'G';
    std::cout << "named owner: " << live << '\n';
#ifdef DANGLING
    // Compile only. The temporary is destroyed at the end of the declaration.
    std::string_view dead = std::string("green");
    std::cout << dead << '\n';
#endif
}
