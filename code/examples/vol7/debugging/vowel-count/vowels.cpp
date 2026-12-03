#include <iostream>
#include <string>

bool is_vowel(char c) {
    return c == 'a' || c == 'e' || c == 'i' || c == 'o';
}

std::size_t count_vowels(const std::string& text) {
    std::size_t count = 0;
    for (char c : text) {
        if (is_vowel(c)) {
            ++count;
        }
    }
    return count;
}

int main() {
    const std::string text = "visualization";
    std::cout << text << " 里有 " << count_vowels(text) << " 个元音字母\n";
    return 0;
}
