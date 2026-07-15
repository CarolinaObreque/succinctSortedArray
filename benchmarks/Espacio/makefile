CXX := g++
CXXFLAGS := -O3 -march=native -std=c++23 -Wall 


# Directorios de includes añadir ruta
INCLUDES := \
  #  -lsdsl -ldivsufsort -ldivsufsort64

# Activa las implementaciones que quieras
DEFINES := \
#  -DHAVE_SDSL

SRC := benchmark.cpp
TARGET := benchmark

all: $(TARGET)

$(TARGET): $(SRC)
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(DEFINES) $^ -o $@

clean:
	rm -f $(TARGET)

.PHONY: all clean