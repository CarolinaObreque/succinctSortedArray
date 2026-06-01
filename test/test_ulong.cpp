#include <vector>
#include <cstdint>
#include <iostream>
#include <random>
#include <cmath>


#include "../include/SuccinctArray.hpp"  

using ulong = unsigned long;

int main() {

    //distribucion normal de 4 bytes (32 bits)
    //std::vector<ulong> values(1000);
    //std::mt19937_64 rng(12345);
    //std::normal_distribution<double> dist(1ULL << 30, 1ULL << 29); // Media en 2^30 (4 bytes), desviación amplia para cubrir hasta 8 bytes
    //for (auto &v : values) {
    //    v = static_cast<ulong>(dist(rng));
    //}
    std::vector<ulong> values = {1,3,5,7};
    ulong n = values.size();
    uint8_t b = 64;// bytes por valor (en este caso, 8 bytes = 64 bits)

    ulong total_bits = n * b;
    ulong word_size = sizeof(ulong) * 8;
    ulong num_words = (total_bits + word_size - 1) / word_size;

    std::vector<ulong> bitstream(num_words, 0);

    ulong bit_pos = 0;

    for (ulong v : values) {
        ulong word_idx = bit_pos / word_size;
        ulong offset = bit_pos % word_size;

        bitstream[word_idx] |= (v << offset);

        // si cruza palabra (caso más divertido)
        if (offset + b > word_size) {
            bitstream[word_idx + 1] |= (v >> (word_size - offset));
        }

        bit_pos += b;
    }

    std::cout << values.size() << " values encoded into " << bitstream.size() << " words.\n";
    //tamaño en bytes del bitstream


    // ahora sí
    SuccinctArray<ulong> sa(bitstream.data(), n, b);
    sa.debug_print();
    sa.debug_stats();

    SuccinctArray<ulong> sa1(values);
    sa1.debug_print();
    sa1.debug_stats();

    SuccinctArray<uint8_t>sa2(sa);
    sa2.debug_print();
    sa2.debug_stats();


    SuccinctArray<ulong> sa3 = sa;
    sa3.debug_print();
    sa3.debug_stats();

    SuccinctArray<uint32_t> sa4 = sa3;
    sa4.debug_print();
    sa4.debug_stats();

    return 0;
}