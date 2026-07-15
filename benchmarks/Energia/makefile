CXX := g++
CXXFLAGS := -O3 -march=native-std=c++23 -Wall -Wextra

# Directorios de includes añadir ruta
INCLUDES := \
  #  -I/

# Activa las implementaciones que quieras
DEFINES := \
#  -DHAVE_BOOST
 #   -DHAVE_SKA_SORT \
 #   -DHAVE_IPS4O\
 #  -DHAVE_VQSORT\
 #  -DHAVE_VQSORT_128

SRC := benchmark_energia.cpp
TARGET := benchmark

all: $(TARGET)

$(TARGET): $(SRC)
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(DEFINES) $^ -o $@

clean:
	rm -f $(TARGET)

.PHONY: all clean