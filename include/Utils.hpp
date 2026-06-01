#pragma once
#include <cstdint>
#include <vector>

namespace utils {

template<typename T>
uint8_t bytes_needed_for_value(const T& v) {
    // CASO 1: Es un número nativo (uint64_t, uint32_t, etc.)
        if constexpr (std::is_integral<T>::value) {
            if (v == 0) return 1;
            #if defined(__GNUC__) || defined(__clang__)
                // Usamos clzll casteando a 64 bits
                return ((64 - __builtin_clzll((uint64_t)v)) + 7) / 8;
            #else
                uint8_t b = 1;
                while (b < 8 && v >= (1ULL << (b * 8))) b++;
                return b;
            #endif
        } 
        // CASO 2: Es una estructura (como UInt256)
        else {
            // Leemos la memoria cruda de la estructura byte por byte
            const uint8_t* ptr = reinterpret_cast<const uint8_t*>(&v);
            
            // Recorremos desde el final (byte más significativo) hacia el inicio
            // sizeof(T) nos dará 32 para UInt256
            for (int i = sizeof(T) - 1; i >= 0; --i) {
                if (ptr[i] != 0) return i + 1;
            }
            return 1; // Si es todo 0, ocupa 1 byte
        }
    }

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
