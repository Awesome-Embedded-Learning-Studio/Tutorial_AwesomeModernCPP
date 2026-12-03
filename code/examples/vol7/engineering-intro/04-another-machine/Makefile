CXX      := g++
CXXFLAGS := -std=c++20 -Wall -Wextra -Iinclude

hello: main.cpp greet.cpp include/greet.h
	$(CXX) $(CXXFLAGS) main.cpp greet.cpp -o $@

.PHONY: clean
clean:
	rm -f hello
