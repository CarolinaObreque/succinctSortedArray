CXX := g++
CXXFLAGS := -O3 -march=native -std=c++23 -Wall 


SRC := benchmark.cpp
TARGET := benchmark

all: $(TARGET)

$(TARGET): $(SRC)
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(DEFINES) $^ -o $@

clean:
	rm -f $(TARGET)

.PHONY: all clean