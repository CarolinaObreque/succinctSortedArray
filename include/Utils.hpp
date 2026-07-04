#pragma once
#include <cstdint>
#include <vector>
#include "Config.hpp"
#include "bigUInts/BigUInt.hpp"
#if SUCCINCT_HAS_BOOST
    #include <boost/multiprecision/cpp_int.hpp>
#endif

namespace utils {
template<typename T>
std::enable_if_t<std::is_integral_v<T> && std::is_unsigned_v<T> && sizeof(T) <= 8, uint8_t>
bytes_needed_for_value(const T& v) {
    if (v == 0) return 1;

#if defined(__GNUC__) || defined(__clang__)
    return ((64 - __builtin_clzll((uint64_t)v)) + 7) / 8;
#else
    uint8_t b = 1;
    while (b < sizeof(T) && v >= (T(1) << (b * 8))) b++;
    return b;
#endif
}

#if SUCCINCT_HAS_BOOST
template<typename Backend, boost::multiprecision::expression_template_option ET>
uint8_t bytes_needed_for_value(
    const boost::multiprecision::number<Backend, ET>& v
) {
    using boost::multiprecision::msb;

    if (v == 0) return 1;

    size_t bits = msb(v) + 1;
    return (bits + 7) / 8;
}
#endif

template<size_t Bytes>
uint8_t bytes_needed_for_value(const BigUInt<Bytes>& v) {
    for (int i = Bytes - 1; i >= 0; --i) {
        if (v.data[i] != 0)
            return i + 1;
    }
    return 1;
}

#if SUCCINCT_HAS_UINT128
uint8_t bytes_needed_for_value(__uint128_t v)
{
    if(v == 0)
        return 1;

    uint8_t bytes = 0;

    while(v)
    {
        ++bytes;
        v >>= 8;
    }

    return bytes;
}
#endif

#if SUCCINCT_HAS_BITINT128
inline uint8_t bytes_needed_for_value(unsigned _BitInt(128) v) {
    if (v == 0) return 1;
    const uint8_t* bytes = reinterpret_cast<const uint8_t*>(&v);
    for (int i = sizeof(v) - 1; i >= 0; --i) {
        if (bytes[i] != 0) return i + 1;
    }
    return 1;
}
#endif

#if SUCCINCT_HAS_BITINT256
inline uint8_t bytes_needed_for_value(unsigned _BitInt(256) v) {
    if (v == 0) return 1;
    const uint8_t* bytes = reinterpret_cast<const uint8_t*>(&v);
    for (int i = sizeof(v) - 1; i >= 0; --i) {
        if (bytes[i] != 0) return i + 1;
    }
    return 1;
}
#endif

template<typename T>
void radixSort(std::vector<T>& arr, uint8_t num_bytes) {
        size_t n = arr.size();
        if (n <= 1) return;

        std::vector<T> output(n);
        std::vector<T>* input_ptr = &arr;
        std::vector<T>* output_ptr = &output;

        // Iteramos por CADA BYTE (0, 1, 2... num_bytes-1)
        for (uint8_t byte_idx = 0; byte_idx < num_bytes; ++byte_idx) {
            size_t count[256] = {0};

            // A. Contar
            for (size_t i = 0; i < n; ++i) {
                // Truco de magia: Leemos el byte directamente de la memoria del objeto
                // Esto evita necesitar el operador >> para structs grandes
                const uint8_t* obj_bytes = reinterpret_cast<const uint8_t*>(&(*input_ptr)[i]);
                count[obj_bytes[byte_idx]]++;
            }

            // B. Acumular
            for (int i = 1; i < 256; ++i) {
                count[i] += count[i - 1];
            }

            // C. Ordenar (Estable)
            for (int i = (int)n - 1; i >= 0; --i) {
                const uint8_t* obj_bytes = reinterpret_cast<const uint8_t*>(&(*input_ptr)[i]);
                uint8_t bucket = obj_bytes[byte_idx];
                
                (*output_ptr)[count[bucket] - 1] = (*input_ptr)[i];
                count[bucket]--;
            }

            // D. Swap pointers
            std::swap(input_ptr, output_ptr);
        }

        // Si los datos quedaron en el buffer auxiliar, moverlos al original
        if (input_ptr != &arr) {
            arr = *input_ptr; // Move assignment (rápido)
        }
    }

using ulong = unsigned long;
template <typename T>
inline T decode_bitstream(
    ulong* X,
    ulong i,
    uint8_t b
) {
    T value = 0;

    for (uint8_t j = 0; j < b; j++) {

        ulong bit_pos = i * b + j;

        ulong word = X[bit_pos / 64];
        uint8_t offset = bit_pos % 64;

        ulong bit = (word >> offset) & 1ULL;

        value |= (bit << j);
    }

    return value;
}
}
