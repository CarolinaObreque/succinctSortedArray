#pragma once

#include <vector>
#include <cstdint>
#include <map>
#include <iostream>
#include <algorithm>
#include <cstring> // memcpy, memmove
#include <stdexcept>
#include <type_traits>

template <typename T>
class SuccintArraySimple {
    static_assert(std::is_unsigned<T>::value, "T debe ser unsigned.");
    static_assert(sizeof(T) <= 16, "T max 128 bits.");

private:
    using Value = T;

    // =========================================================
    // STRUCT BUCKET: Reemplazo manual de sdsl::int_vector
    // Mantiene un solo array gigante de bytes
    // =========================================================
    struct Bucket {
        uint8_t* data = nullptr;
        size_t count = 0;      // Elementos lógicos (used_counts_)
        size_t capacity = 0;   // Capacidad física
        uint8_t width = 0;     // Ancho de byte

        Bucket() = default;
        Bucket(size_t cap, uint8_t w) : count(0), capacity(cap), width(w) {
            if (cap > 0 && w > 0) {
                data = new uint8_t[cap * w];
                // Opcional: limpiar memoria
                // std::memset(data, 0, cap * w); 
            }
        }

        // Destructor
        ~Bucket() { if (data) delete[] data; }

        // Move Constructor (Vital para std::map)
        Bucket(Bucket&& other) noexcept 
            : data(other.data), count(other.count), capacity(other.capacity), width(other.width) {
            other.data = nullptr; other.count = 0; other.capacity = 0;
        }

        // Move Assignment
        Bucket& operator=(Bucket&& other) noexcept {
            if (this != &other) {
                if (data) delete[] data;
                data = other.data; count = other.count; capacity = other.capacity; width = other.width;
                other.data = nullptr; other.count = 0; other.capacity = 0;
            }
            return *this;
        }

        // Deshabilitar copia para evitar doble free accidental
        Bucket(const Bucket&) = delete;
        Bucket& operator=(const Bucket&) = delete;

        // --- ACCESO ---
        inline Value get(size_t index) const {
            Value val = 0;
            // Copia directa de memoria (rápido y seguro por endianness en x64)
            // Asume Little Endian
            std::memcpy(&val, data + (index * width), width);
            return val;
        }

        inline void set(size_t index, Value val) {
            std::memcpy(data + (index * width), &val, width);
        }

        // --- GESTIÓN ---
        void resize(size_t new_cap) {
            if (new_cap == capacity) return;
            uint8_t* new_data = new uint8_t[new_cap * width];
            
            if (data) {
                // Copiar solo la parte válida
                size_t items_to_copy = std::min(count, new_cap);
                std::memcpy(new_data, data, items_to_copy * width);
                delete[] data;
            }
            data = new_data;
            capacity = new_cap;
        }

        // Desplazamiento de memoria para INSERT (hacia la derecha)
        // Equivalente a: for(j=count; j>i; j--) vec[j] = vec[j-1]
        void shift_right_and_insert(size_t index, Value val) {
            if (index < count) {
                size_t dest_offset = (index + 1) * width;
                size_t src_offset = index * width;
                size_t bytes_to_move = (count - index) * width;
                std::memmove(data + dest_offset, data + src_offset, bytes_to_move);
            }
            set(index, val);
            count++;
        }

        // Desplazamiento de memoria para ERASE (hacia la izquierda)
        void erase_at(size_t index) {
            if (index < count - 1) {
                size_t dest_offset = index * width;
                size_t src_offset = (index + 1) * width;
                size_t bytes_to_move = (count - 1 - index) * width;
                std::memmove(data + dest_offset, data + src_offset, bytes_to_move);
            }
            count--;
        }
    };

public:
    constexpr static double OVERHEAD_FACTOR = 0.10; 

    SuccintArraySimple() = default;

    SuccintArraySimple(const std::vector<Value> &items) {
        // 1. Contar
        std::map<uint8_t, size_t> counts;
        for (const auto &v : items) {
            counts[bytes_needed_for_value(v)]++;
        }

        // 2. Asignar memoria
        for (auto const& [bytes, count] : counts) {
            size_t capacity = count + (size_t)(count * OVERHEAD_FACTOR);
            if (count > 0 && capacity == count) capacity++; 

            // Construimos el Bucket directamente en el mapa
            // Usamos emplace para evitar copias
            buckets_.emplace(std::piecewise_construct,
                             std::forward_as_tuple(bytes),
                             std::forward_as_tuple(capacity, bytes));
        }

        // 3. Llenar (Inserción directa al final, ya que haremos sort)
        for (const auto &v : items) {
            uint8_t b = bytes_needed_for_value(v);
            Bucket &bucket = buckets_.at(b);
            bucket.set(bucket.count, v);
            bucket.count++;
        }
        
        this->sort();
    }

    // --- LOOKUP ---
    Value lookup(std::size_t index) const {
        size_t accumulated = 0;
        
        for (const auto &pair : buckets_) {
            const Bucket &bucket = pair.second;
            
            if (index < accumulated + bucket.count) {
                return bucket.get(index - accumulated);
            }
            accumulated += bucket.count;
        }
        throw std::out_of_range("Índice fuera de rango global");
    }

    // --- INSERT ---
    void insert(Value v) {
        uint8_t b = bytes_needed_for_value(v);

        // Crear bucket si no existe
        auto it = buckets_.find(b);
        if (it == buckets_.end()) {
            size_t initial_cap = 1 + (size_t)(1 * OVERHEAD_FACTOR);
            // Insertar y obtener iterador
            it = buckets_.emplace(std::piecewise_construct,
                                  std::forward_as_tuple(b),
                                  std::forward_as_tuple(initial_cap, b)).first;
        }

        Bucket &bucket = it->second;

        // 1. Resize si es necesario
        if (bucket.count >= bucket.capacity) {
            size_t new_cap = bucket.capacity + (size_t)(bucket.capacity * OVERHEAD_FACTOR) + 1;
            bucket.resize(new_cap);
        }

        // 2. Insertion Sort Local
        // Buscamos la posición donde insertar (binary search local o lineal inversa)
        // Como 'insert' suele ser para valores aleatorios, lineal inversa está bien si son pocos,
        // pero memmove es tan rápido que encontrar el índice correcto es lo importante.
        
        size_t i = bucket.count;
        // Optimization: check last element first
        if (i > 0 && bucket.get(i - 1) <= v) {
            // Va al final, i se queda en count
        } else {
            // Busqueda binaria para encontrar el índice de inserción (Lower Bound)
            size_t L = 0, R = bucket.count;
            while (L < R) {
                size_t mid = L + (R - L) / 2;
                if (bucket.get(mid) < v) L = mid + 1;
                else R = mid;
            }
            i = L;
        }

        // 3. Mover memoria e insertar
        bucket.shift_right_and_insert(i, v);
    }

    // --- ERASE ---
    void erase(Value v) {
        uint8_t b = bytes_needed_for_value(v);
        auto it = buckets_.find(b);
        if (it == buckets_.end()) return;

        Bucket &bucket = it->second;

        // Búsqueda binaria para encontrar el elemento
        size_t L = 0, R = bucket.count;
        while (L < R) {
            size_t mid = L + (R - L) / 2;
            Value val = bucket.get(mid);
            if (val < v) L = mid + 1;
            else if (val > v) R = mid;
            else {
                // Encontrado en 'mid'
                bucket.erase_at(mid);
                return;
            }
        }
    }
    
    // Total elementos
    std::size_t size() const noexcept {
        size_t s = 0;
        for (const auto &p : buckets_) s += p.second.count;
        return s;
    }

    // Memoria en bytes
    size_t size_in_bytes() const {
        size_t total = 0;
        for (const auto &p : buckets_) {
            total += p.second.capacity * p.second.width;
        }
        // Overhead del mapa (De la estructura Bucket)
        total += buckets_.size() * (sizeof(uint8_t) + sizeof(Bucket) + 32); 
        return total;
    }

    void sort() {
        for (auto &pair : buckets_) {
            Bucket &bucket = pair.second;
            if (bucket.count > 0) {
                // Extraer a buffer (std::vector gestiona la memoria temporal)
                std::vector<Value> buffer(bucket.count);
                for(size_t i=0; i<bucket.count; ++i) buffer[i] = bucket.get(i);
                
                // Ordenar
                radixSortOptimized(buffer, bucket.width);
                
                // Escribir de vuelta
                for(size_t i=0; i<bucket.count; ++i) bucket.set(i, buffer[i]);
            }
        }
    }

    // Búsqueda Binaria Global
    std::ptrdiff_t bbsearch(Value v) const {
        uint8_t target_b = bytes_needed_for_value(v);
        auto it = buckets_.find(target_b);
        if (it == buckets_.end()) return -1;

        const Bucket &bucket = it->second;

        // 1. Offset Global
        size_t global_offset = 0;
        for (const auto& pair : buckets_) {
            if (pair.first < target_b) global_offset += pair.second.count;
            else break;
        }

        // 2. Búsqueda Binaria Local
        size_t left = 0;
        size_t right = bucket.count;

        while (left < right) {
            size_t mid = left + (right - left) / 2;
            Value val = bucket.get(mid);
            
            if (val < v) {
                left = mid + 1;
            } else if (val > v) {
                right = mid;
            } else {
                return (std::ptrdiff_t)(global_offset + mid);
            }
        }
        return -1;
    }
    void debug_print(std::ostream &os = std::cout) const {
        size_t total_bytes = size_in_bytes();
        os << "SuccintArraySimple: Elements=" << size() << ", Memory=" << total_bytes << " bytes\n";
        
        for (const auto &p : buckets_) {
            os << "  Bucket " << (int)p.first << " bytes: " 
               << p.second.count << " elements.\n";
            for (size_t i = 0; i < p.second.count; ++i) {
                os << "    Value=" << p.second.get(i) << "\n";
            }
        }
    }

private:
    std::map<uint8_t, Bucket> buckets_;

    static uint8_t bytes_needed_for_value(Value v) {
        if (v == 0) return 1;
        #if defined(__GNUC__) || defined(__clang__)
            return ((64 - __builtin_clzll((uint64_t)v)) + 7) / 8;
        #else
            uint8_t b = 1;
            while (b < 8 && v >= (1ULL << (b * 8))) b++;
            return b;
        #endif
    }

    static void radixSortOptimized(std::vector<Value>& arr, uint8_t num_bytes) {
        size_t n = arr.size();
        if (n <= 1) return;

        std::vector<Value> output(n);
        std::vector<Value>* input_ptr = &arr;
        std::vector<Value>* output_ptr = &output;

        for (int shift = 0; shift < num_bytes * 8; shift += 8) {
            size_t count[256] = {0};
            for (size_t i = 0; i < n; ++i) count[((*input_ptr)[i] >> shift) & 0xFF]++;
            for (int i = 1; i < 256; ++i) count[i] += count[i - 1];
            for (int i = (int)n - 1; i >= 0; --i) {
                uint8_t byte = ((*input_ptr)[i] >> shift) & 0xFF;
                (*output_ptr)[count[byte] - 1] = (*input_ptr)[i];
                count[byte]--;
            }
            std::swap(input_ptr, output_ptr);
        }
        if (input_ptr != &arr) arr = *input_ptr;
    }
};