CXXFLAGS ?= -O2 -march=native -std=c++17 -Wall

tsp: main.cpp tsp.hpp
	$(CXX) $(CXXFLAGS) $< -o $@ -lsfml-graphics -lsfml-window -lsfml-system
