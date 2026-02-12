#pragma once

#include <vector>
#include <cstdint>
#include <map>
#include <iostream>
#include <algorithm>
#include <stdexcept>
#include <sdsl/int_vector.hpp>

template <typename T>
class succintArray1 {
    static_assert(std::is_unsigned<T>::value, "T debe ser unsigned.");
    static_assert(sizeof(T) <= 8, "T max 64 bits.");

public:
    using Value = T;

    // Configuración del Overhead (1.1 = 10% extra, 1.5 = 50% extra, etc.)
    constexpr static double OVERHEAD_FACTOR = 0.10; 

    succintArray1() = default;

    succintArray1(const std::vector<Value> &items) {
        // 1. Contar
        std::map<uint8_t, size_t> counts;
        for (const auto &v : items) {
            counts[bytes_needed_for_value(v)]++;
        }

        // 2. Asignar con OVERHEAD
        for (auto const& [bytes, count] : counts) {
            // Calculamos capacidad con el 10% extra (mínimo 1 espacio extra si count > 0)
            size_t capacity = count + (size_t)(count * OVERHEAD_FACTOR);
            if (count > 0 && capacity == count) capacity++; // Asegurar al menos 1 hueco si hay datos

            // Inicializamos vector físico
            buckets_[bytes] = sdsl::int_vector<>(capacity, 0, bytes * 8);
            
            // Inicializamos contador lógico (elementos reales)
            used_counts_[bytes] = 0; // Se llenará abajo
        }

        // 3. Llenar
        // Nota: No usamos insert() aquí para hacerlo masivo y rápido
        for (const auto &v : items) {
            uint8_t b = bytes_needed_for_value(v);
            size_t idx = used_counts_[b]++; // Usamos y luego incrementamos
            buckets_[b][idx] = v;
        }
        this->sort();
    }

    // --- LOOKUP OPTIMIZADO ---
    // Ahora usa used_counts_ en lugar del tamaño físico del vector
    Value lookup(std::size_t index) const {
        size_t accumulated = 0;
        
        // Iteramos los contadores lógicos
        for (const auto &p : used_counts_) {
            uint8_t b = p.first;
            size_t count = p.second; // Cantidad REAL de elementos

            if (index < accumulated + count) {
                // El elemento está en este bucket
                size_t local_index = index - accumulated;
                return buckets_.at(b)[local_index];
            }
            accumulated += count;
        }
        throw std::out_of_range("Índice fuera de rango global");
    }

    // --- INSERT CON OVERHEAD ---
    void insert(Value v) {
        uint8_t b = bytes_needed_for_value(v);

        // Si el bucket no existe, lo creamos
        if (buckets_.find(b) == buckets_.end()) {
            size_t initial_cap = 1 + (size_t)(1 * OVERHEAD_FACTOR); // Mínimo 1
            buckets_[b] = sdsl::int_vector<>(initial_cap, 0, b * 8);
            used_counts_[b] = 0;
        }

        auto &vec = buckets_[b];
        size_t &logical_n = used_counts_[b]; // Referencia al contador lógico
        size_t physical_cap = vec.size();

        // 1. Verificar si necesitamos redimensionar (se llenó el overhead)
        if (logical_n >= physical_cap) {
            // Estrategia de crecimiento: Nuevo tamaño = actual + 10% + 1
            size_t new_cap = physical_cap + (size_t)(physical_cap * OVERHEAD_FACTOR) + 1;
            vec.resize(new_cap);
            // SDSL mantiene los datos al hacer resize, y el ancho de bits se conserva
        }

        // 2. Lógica de Insertion Sort (desplazar elementos)
        // Solo movemos los elementos "lógicos", ignorando la basura del final
        size_t i = logical_n;
        while (i > 0 && vec[i - 1] > v) {
            vec[i] = vec[i - 1];
            i--;
        }
        vec[i] = v;
        
        // 3. Actualizar conteo lógico
        logical_n++;
    }

    // --- ERASE CON OVERHEAD ---
    void erase(Value v) {
        uint8_t b = bytes_needed_for_value(v);
        if (buckets_.find(b) == buckets_.end()) return;

        auto &vec = buckets_[b];
        size_t &logical_n = used_counts_[b];

        for (size_t i = 0; i < logical_n; ++i) {
            if (vec[i] == v) {
                // Mover elementos para tapar el hueco
                // Solo movemos hasta el final lógico
                for (size_t j = i; j < logical_n - 1; ++j) {
                    vec[j] = vec[j + 1];
                }
                
                // Reducimos el contador lógico. 
                // NO hacemos resize hacia abajo (dejamos el hueco como overhead disponible)
                logical_n--;
                
                // Opcional: Si sobra demasiada memoria (ej: 50%), podrías hacer shrink_to_fit aquí
                // si quieres ser agresivo con la memoria.
                return;
            }
        }
    }
    
    // Total de elementos REALES
    std::size_t size() const noexcept {
        size_t s = 0;
        for (const auto &p : used_counts_) s += p.second;
        return s;
    }

    // Uso de memoria REAL (incluyendo el overhead desperdiciado)
    size_t size_in_bytes() const {
        size_t total_bits = 0;
        for (const auto &p : buckets_) {
            total_bits += p.second.bit_size(); 
        }
        // Sumamos el overhead de los mapas de control (aprox)
        size_t map_overhead = buckets_.size() * (sizeof(uint8_t) + sizeof(size_t)); 
        return (total_bits / 8) + map_overhead;
    }

    void debug_print(std::ostream &os = std::cout) const {
        os << "SA: Elements=" << size() << " (Logical) | Mem=" << size_in_bytes() << " bytes\n";
        for (const auto &p : buckets_) {
            uint8_t b = p.first;
            size_t log_sz = used_counts_.at(b);
            size_t phys_sz = p.second.size();
            
            os << " Bucket " << (int)b << "B: " 
               << log_sz << "/" << phys_sz << " used (" 
               << (phys_sz - log_sz) << " slots free)\n";
            if (log_sz < 10) {
                for (size_t i = 0; i < log_sz; ++i) {
                    os << "    Value=" << p.second[i] << "\n";
                }
            }
        }
    }

    // IMPORTANTE: El sort debe actualizarse para respetar el logical size
    void sort() {
        for (auto &p : buckets_) {
            uint8_t b = p.first;
            auto &vec = p.second;
            size_t n = used_counts_[b]; // Solo ordenamos los elementos válidos

            if (n > 0) {
                std::vector<uint64_t> buffer(n);
                // Leer solo n elementos
                for(size_t i=0; i<n; ++i) buffer[i] = vec[i];
                
                // Ordenar

                //std::sort(buffer.begin(), buffer.end()); // Usando std::sort por simplicidad ahora
                radixSortOptimized(buffer, b); // Usando Radix Sort optimizado
                // Escribir solo n elementos
                for(size_t i=0; i<n; ++i) vec[i] = buffer[i];
            }
        }
    }
    // Búsqueda Binaria (requiere que los buckets estén ordenados)
    std::ptrdiff_t bbsearch(Value v) const {
        uint8_t target_b = bytes_needed_for_value(v);
        auto it = buckets_.find(target_b);
        if (it == buckets_.end()) return -1;

        // 1. Calcular el offset global (cuántos elementos hay antes de este bucket)
        size_t global_offset = 0;
        for (const auto& [b, count] : used_counts_) {
            if (b < target_b) {
                global_offset += count;
            } else {
                break; // Llegamos al bucket de nuestro número
            }
        }

        // 2. Búsqueda Binaria Local
        const auto &vec = it->second;
        size_t left = 0;
        size_t right = used_counts_.at(target_b); // <--- Límite lógico

        while (left < right) {
            size_t mid = left + (right - left) / 2;
            if (vec[mid] < v) {
                left = mid + 1;
            } else if (vec[mid] > v) {
                right = mid;
            } else {
                // 3. Retornar posición local + offset acumulado
                return (std::ptrdiff_t)(global_offset + mid);
            }
        }

        return -1;
    }

private:
    static uint8_t bytes_needed_for_value(uint64_t v) {
        if (v == 0) return 1;
        #if defined(__GNUC__) || defined(__clang__)
            int zeros = __builtin_clzll(v);
            return ((64 - zeros) + 7) / 8;
        #else
            uint8_t b = 1;
            while (b < 8 && v >= (1ULL << (b * 8))) b++;
            return b;
        #endif
    }
    static void radixSortOptimized(std::vector<uint64_t>& arr, uint8_t num_bytes) {
        size_t n = arr.size();
        if (n <= 1) return;

        std::vector<uint64_t> output(n); // Buffer auxiliar
        std::vector<uint64_t>* input_ptr = &arr;
        std::vector<uint64_t>* output_ptr = &output;

        // Solo iteramos las veces necesarias según el bucket (1, 2, 3...)
        // Si el bucket es de 3 bytes, el loop corre shift=0, 8, 16. Y para.
        for (int shift = 0; shift < num_bytes * 8; shift += 8) {
            size_t count[256] = {0};

            // A. Contar (acceso rápido a memoria std::vector)
            for (size_t i = 0; i < n; ++i) {
                count[((*input_ptr)[i] >> shift) & 0xFF]++;
            }

            // B. Acumular
            for (int i = 1; i < 256; ++i) {
                count[i] += count[i - 1];
            }

            // C. Ordenar en el buffer de salida (estable)
            for (int i = (int)n - 1; i >= 0; --i) {
                uint8_t byte = ((*input_ptr)[i] >> shift) & 0xFF;
                (*output_ptr)[count[byte] - 1] = (*input_ptr)[i];
                count[byte]--;
            }

            // D. SWAP de punteros (Ping-Pong)
            // En lugar de copiar todo de vuelta, simplemente intercambiamos qué vector es cuál.
            std::swap(input_ptr, output_ptr);
        }

        // Si después de los intercambios, los datos válidos quedaron en 'output',
        // los copiamos al vector original 'arr'.
        // (Si hicimos un número par de pasos, input_ptr ya apunta a &arr, no hace falta hacer nada).
        if (input_ptr != &arr) {
            arr = *input_ptr;
        }
    }

    // Datos físicos
    std::map<uint8_t, sdsl::int_vector<>> buckets_;
    
    // NUEVO: Datos lógicos (cuántos elementos reales hay en cada bucket)
    std::map<uint8_t, size_t> used_counts_;
};