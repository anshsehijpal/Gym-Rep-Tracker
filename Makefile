CXX ?= c++
CXXFLAGS ?= -std=c++11 -Wall -Wextra -Werror -O2

.PHONY: test clean

test: build/rep_cycle_test
	./build/rep_cycle_test

build/rep_cycle_test: tests/rep_cycle_test.cpp repcountercode_final/RepCycleTracker.h
	mkdir -p build
	$(CXX) $(CXXFLAGS) $< -o $@

clean:
	rm -rf build
