#pragma once

#include <vector>
#include <cstdint>
#include <map>
#include <iostream>
#include <algorithm>
#include <cstring> // memcpy, memmove
#include <cmath>   // sqrt
#include <stdexcept>
#include <immintrin.h>

template <typename T>
class SuccintArraySIMD {
    //static_assert(std::is_unsigned<T>::value, "T debe ser unsigned.");

private:
    using Value = T;
    // =========================================================
    // STRUCT PARTITION: Gestión manual de memoria cruda
    // =========================================================
    struct Partition {
        uint8_t* data = nullptr; // Puntero al arreglo de bytes
        uint32_t count = 0;      // Elementos lógicos (usados)
        uint32_t capacity = 0;   // Capacidad física (slots)
        uint8_t width = 0;       // Ancho en bytes de cada elemento
        size_t start_index = 0;
        Value max_val = 0;    // Router: Valor máximo en esta partición

        // Constructores
        Partition() = default;
        Partition(size_t cap, uint8_t w) : count(0), capacity(cap), width(w), max_val(0) {
            if (cap > 0 && w > 0) {
                data = new uint8_t[cap * w];
                std::memset(data, 0, cap * w);
            }
        }

        // Regla de los 5: Destructor
        ~Partition() {
            if (data) {
                delete[] data;
                data = nullptr;
            }
        }

        // Regla de los 5: Constructor de Movimiento (Vital para std::vector<Partition>)
        Partition(Partition&& other) noexcept 
            : data(other.data), count(other.count), capacity(other.capacity), 
              width(other.width), max_val(other.max_val) {
            other.data = nullptr;
            other.count = 0;
            other.capacity = 0;
        }

        // Regla de los 5: Asignación por Movimiento
        Partition& operator=(Partition&& other) noexcept {
            if (this != &other) {
                if (data) delete[] data;
                data = other.data;
                count = other.count;
                capacity = other.capacity;
                width = other.width;
                max_val = other.max_val;
                
                other.data = nullptr;
                other.count = 0;
                other.capacity = 0;
            }
            return *this;
        }

        // --- Operaciones de bajo nivel ---

        // Leer valor
        Value get(size_t index) const {
            size_t offset = index * width;
            T val; 
            // Inicializar en 0 por si T es numérico
            std::memset(&val, 0, sizeof(Value)); 

            // Copiar los 'width' bytes guardados al objeto val
            // Esto reconstruye el objeto byte a byte
            for (size_t j = 0; j < width; ++j) {
                // Asumiendo Little Endian (lo estándar en x64/ARM)
                ((uint8_t*)&val)[j] = data[offset + j];
            }
            return val;
        }
        //Escribir valor
        void set(size_t index, const Value& val) {
            size_t offset = index * width;
            const uint8_t* val_bytes = (const uint8_t*)&val;

            for (size_t j = 0; j < width; ++j) {
                data[offset + j] = val_bytes[j];
            }
        }

        // Redimensionar con migración de datos
        void resize(size_t new_cap) {
            if (new_cap == capacity) return;
            
            uint8_t* new_data = new uint8_t[new_cap * width];
            std::memset(new_data, 0, new_cap * width); // Limpiar memoria nueva

            if (data) {
                // Copiar solo la parte válida
                size_t bytes_to_copy = std::min((size_t)capacity, new_cap) * width;
                std::memcpy(new_data, data, bytes_to_copy);
                delete[] data;
            }
            data = new_data;
            capacity = new_cap;
        }

        // Insertar desplazando memoria (memmove es más rápido que loop)
        void insert_at(size_t index, Value val) {
            // Desplazar a la derecha desde index
            if (index < count) {
                size_t dest_offset = (index + 1) * width;
                size_t src_offset = index * width;
                size_t bytes_to_move = (count - index) * width;
                std::memmove(data + dest_offset, data + src_offset, bytes_to_move);
            }
            set(index, val);
            count++;
        }

        // Borrar desplazando memoria
        void erase_at(size_t index) {
            if (index < count - 1) {
                size_t dest_offset = index * width;
                size_t src_offset = (index + 1) * width;
                size_t bytes_to_move = (count - 1 - index) * width;
                std::memmove(data + dest_offset, data + src_offset, bytes_to_move);
            }
            count--;
        }

        bool is_full() const { return count >= capacity; }
        size_t size_bytes() const { return capacity * width; }
    };

    // =========================================================
    // MIEMBROS DE SuccintArraySIMD
    // =========================================================
    
    // Mapa: Ancho de byte -> Lista de Particiones
    //std::map<uint8_t, std::vector<Partition>> buckets_;

    // Modificación en SuccintArraySIMD.hpp dentro de la clase, sección private:

    static uint8_t bytes_needed_for_value(const T& v) {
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
    // Estructura contenedora para mantener sincronizados Particiones y Routers
    struct BucketGroup {
        std::vector<Partition> parts;
        std::vector<uint64_t> routers; // Vector contiguo para SIMD (Cache Friendly)
    };

    std::map<uint8_t, BucketGroup> buckets_; // Nuevo mapa principal

    // ---------------------------------------------------------
    // NUEVO MÉTODO SIMD: Encuentra la partición correcta
    // ---------------------------------------------------------
    // Retorna el índice de la primera partición tal que max_val >= v
    size_t find_partition_idx_simd(const std::vector<uint64_t>& routers, uint64_t v) const {
        size_t n = routers.size();
        size_t i = 0;

        // Solo aplicamos AVX2 si es uint64_t y tenemos suficientes datos
        if constexpr (std::is_same<Value, uint64_t>::value) {
            if (n >= 4) {
                const __m256i SIGN_BIT = _mm256_set1_epi64x(0x8000000000000000ULL);
                __m256i v_vec = _mm256_xor_si256(_mm256_set1_epi64x(v), SIGN_BIT);

                for (; i + 3 < n; i += 4) {
                    __m256i r_vec = _mm256_loadu_si256((const __m256i*)&routers[i]);
                    r_vec = _mm256_xor_si256(r_vec, SIGN_BIT);
                    
                    // Buscamos donde v <= router. 
                    // AVX2 solo tiene v > router (GT). 
                    // Si (v > router) es FALSO, entonces (v <= router) es VERDADERO.
                    __m256i cmp = _mm256_cmpgt_epi64(v_vec, r_vec);
                    int mask = _mm256_movemask_pd((__m256d)cmp);
                    
                    // Si mask != 1111 (0xF), significa que en alguna posición v NO es mayor.
                    // Es decir, encontramos un router que es mayor o igual a v.
                    if (mask != 0x0F) {
                        if ((mask & 1) == 0) return i;
                        if ((mask & 2) == 0) return i + 1;
                        if ((mask & 4) == 0) return i + 2;
                        return i + 3;
                    }
                }
            }
        }

        // Fallback Escalar (para cola o tipos no soportados)
        for (; i < n; ++i) {
            if (v <= routers[i]) return i;
        }
        return n > 0 ? n - 1 : 0;
    }

public:
    constexpr static double OVERHEAD_FACTOR = 0.10; 

    SuccintArraySIMD() = default;

    // CONSTRUCTOR: Construye particiones, llena sucio y ordena al final
    SuccintArraySIMD(const std::vector<Value> &items) {
        // 1. Contar frecuencias
        std::map<uint8_t, size_t> counts;
        for (const auto &v : items) counts[bytes_needed_for_value(v)]++;

        // 2. Crear estructura de particiones (Esqueleto)
        std::map<uint8_t, size_t> current_part_idx;

        for (auto const& [bytes, total_count] : counts) {
            if (total_count == 0) continue;

            // S = sqrt(N) para balancear
            size_t S = std::max(1UL, (size_t)std::sqrt(total_count));
            size_t num_parts = (total_count + S - 1) / S;

            
            //size_t num_parts =std::max(1UL, (size_t)std::log2(total_count));

            // 2. Calcular el tamaño S de cada partición en base al número de partes
            //S = Techo(total_count / num_parts)
            //size_t S = (total_count + num_parts - 1) / num_parts;

            for (size_t i = 0; i < num_parts; ++i) {
                // Cálculo de capacidad inicial + overhead
                size_t items_in_part = std::min(S, total_count - (i * S));
                size_t cap = items_in_part + (size_t)(items_in_part * OVERHEAD_FACTOR);
                if (cap < items_in_part + 2) cap = items_in_part + 2;

                buckets_[bytes].parts.emplace_back(cap, bytes);
                buckets_[bytes].routers.push_back(0); // Inicializar router en 0
            }
            
            current_part_idx[bytes] = 0;
        }

        // 3. Llenar secuencialmente (Sin orden)
        for (const auto &v : items) {
            uint8_t b = bytes_needed_for_value(v);
            auto &group = buckets_[b]; auto &parts = group.parts;
            size_t &idx = current_part_idx[b];

            // Si la partición actual se llenó (lógicamente), avanzar
            if (parts[idx].is_full()) {
                if (idx < parts.size() - 1) idx++;
                else {
                    // Caso raro: overflow no calculado, resize de emergencia
                    size_t new_cap = parts[idx].capacity * 1.5;
                    parts[idx].resize(new_cap);
                }
            }
            
            Partition &p = parts[idx];
            p.set(p.count, v);
            p.count++;
        }

        // 4. Ordenar todo y establecer max_val
        this->sort();
    }

    // --- ORDENAR Y DISTRIBUIR ---
    void sort() {
        // 1. Contador global para el offset absoluto
        size_t current_global_offset = 0; 
        std::vector<Value> buffer; // 1. Declarar afuera

        for (auto &pair : buckets_) {
            uint8_t width = pair.first;
            auto &group = pair.second;      // <--- CAMBIO
            auto &parts = group.parts;      // <--- CAMBIO
            auto &routers = group.routers;  // <--- CAMBIO
            if (parts.empty()) continue;
            // A. Recolectar todo a un buffer temporal
            size_t total_items = 0;
            for(const auto &p : parts) total_items += p.count;
             buffer.clear();
            if (buffer.capacity() < total_items) buffer.reserve(total_items);
            for(const auto &p : parts) {
                for(size_t i = 0; i < p.count; ++i) buffer.push_back(p.get(i));
            }
            radixSort(buffer, width);

            // C. Redistribuir
            size_t global_idx_buffer = 0;
            
            // Limpiamos y redimensionamos routers para que coincida con parts
            routers.resize(parts.size()); 

            for(size_t i=0; i < parts.size(); ++i) {
                auto &p = parts[i];
                p.start_index = current_global_offset;

                // ... (Lógica de llenado igual que antes) ...
                size_t original_count = p.count; 
                if (original_count == 0 && global_idx_buffer < total_items) original_count = 1; 
                p.count = 0;
                while(global_idx_buffer < total_items && p.count < p.capacity) {
                    p.set(p.count, buffer[global_idx_buffer]);
                    p.count++;
                    global_idx_buffer++;
                    if (p.count >= p.capacity - (p.capacity * OVERHEAD_FACTOR / 2)) break;
                }
                // ...

                // Actualizar Router interno
                if (p.count > 0) p.max_val = p.get(p.count - 1);
                else p.max_val = 0;

                // CAMBIO CLAVE: Sincronizar el vector externo
                routers[i] = (uint64_t)p.max_val; 

                current_global_offset += p.count;
            }
            
            // Limpieza de particiones vacías al final
            while (!parts.empty() && parts.back().count == 0) {
                parts.pop_back(); 
                routers.pop_back(); // <--- Sincronizar borrado
            }
        }
    }

    // --- LOOKUP ---
    Value lookup(size_t index) const {
        size_t accumulated = 0;
        for (const auto &pair : buckets_) {
            const auto &parts = pair.second.parts; // Acceder al vector interno
            
            for (const auto &p : parts) {
                if (index < accumulated + p.count) {
                    return p.get(index - accumulated);
                }
                accumulated += p.count;
            }
        }
        throw std::out_of_range("Índice global fuera de rango");
    }

    // --- INSERT OPTIMIZADO O(S) ---
    void insert(Value v) {
        uint8_t b = bytes_needed_for_value(v);
        
        // Crear bucket si no existe
        if (buckets_.find(b) == buckets_.end()) {
             // Crear primera partición y router
             buckets_[b].parts.emplace_back(4, b);
             buckets_[b].routers.push_back(0);
             // ... lógica de offset inicial (copiar de tu código anterior) ...
        }

        auto &group = buckets_[b];
        auto &parts = group.parts;
        auto &routers = group.routers;

        // 1. Encontrar Partición con SIMD
        // ---------------------------------------------
        size_t p_idx = find_partition_idx_simd(routers, (uint64_t)v);
        // ---------------------------------------------

        // Corrección de límites
        if (p_idx >= parts.size()) p_idx = parts.size() - 1;

        Partition &target = parts[p_idx];

        // 2. Gestionar Capacidad (Resize)
        if (target.is_full()) {
            size_t extra = (size_t)(target.capacity * OVERHEAD_FACTOR);
            if (extra == 0) extra = 1;
            target.resize(target.capacity + extra);
        }

        // 3. Inserción Local
        size_t i = 0;
        if (target.count > 0 && v > target.max_val) {
            i = target.count;
        } else {
            // Búsqueda lineal local (OJO: aquí podrías optimizar también, pero dejémoslo así por ahora)
            while (i < target.count && target.get(i) < v) i++;
        }

        target.insert_at(i, v);
        
        // 4. Actualizar Routers (Sincronización)
        if (target.count > 0) {
            target.max_val = target.get(target.count - 1);
            routers[p_idx] = (uint64_t)target.max_val; // <--- UPDATE SIMD VECTOR
        }
        
        update_offsets_from(b, p_idx);
    }

    // --- ERASE (ELIMINAR) ---
    void erase(Value v) {
        uint8_t b = bytes_needed_for_value(v);
        
        auto it_bucket = buckets_.find(b);
        if (it_bucket == buckets_.end()) return;

        auto &group = it_bucket->second;
        auto &parts = group.parts;
        auto &routers = group.routers;

        if (parts.empty()) return;

        // 1. Encontrar la partición candidata con SIMD
        //    (Mucho más rápido que iterar linealmente)
        size_t p_idx = find_partition_idx_simd(routers, (uint64_t)v);

        if (p_idx >= parts.size()) return; // No existe

        auto &p = parts[p_idx];

        // Optimizaciones rápidas
        if (p.count == 0) return;
        if (v > p.max_val) return; 
        if (v < p.get(0)) return;

        // 2. Búsqueda Binaria Local
        size_t L = 0;
        size_t R = p.count;
        
        while (L < R) {
            size_t mid = L + (R - L) / 2;
            if (p.get(mid) < v) L = mid + 1;
            else R = mid;
        }

        // 3. Si encontramos el elemento
        if (L < p.count && p.get(L) == v) {
            
            // A. Borrado físico
            p.erase_at(L);

            // B. Actualizar Metadatos y Routers
            if (p.count > 0) {
                // Si borramos el último elemento, el max_val cambió
                if (L == p.count) {
                    p.max_val = p.get(p.count - 1);
                    routers[p_idx] = (uint64_t)p.max_val; // <--- Sincronizar Router
                }
                
                update_offsets_from(b, p_idx);

            } else {
                // CASO CRÍTICO: La partición quedó vacía
                size_t start_of_deleted = p.start_index;

                // Borrar de Particiones
                parts.erase(parts.begin() + p_idx);
                // Borrar de Routers (MANTENER SINCRONIZADO)
                routers.erase(routers.begin() + p_idx);

                // Manejo de offsets tras borrar
                if (p_idx < parts.size()) {
                    parts[p_idx].start_index = start_of_deleted;
                    update_offsets_from(b, p_idx);
                } else {
                    // Borramos la última del bucket
                    if (p_idx > 0) {
                        update_offsets_from(b, p_idx - 1);
                    } else {
                        // El bucket quedó vacío, propagar al siguiente bucket
                        auto it_next = std::next(it_bucket);
                        size_t accumulated = start_of_deleted;
                        for (; it_next != buckets_.end(); ++it_next) {
                            for (auto &next_p : it_next->second.parts) {
                                next_p.start_index = accumulated;
                                accumulated += next_p.count;
                            }
                        }
                    }
                }
            }
        }
    }

    // --- SEARCH BINARIA OPTIMIZADA ---
    std::ptrdiff_t bbsearch(Value v) const {
        uint8_t b = bytes_needed_for_value(v);
        auto it_bucket = buckets_.find(b);
        if (it_bucket == buckets_.end()) return -1;
        
        const auto &group = it_bucket->second;
        const auto &parts = group.parts;
        const auto &routers = group.routers;

        if (parts.empty()) return -1;
        if (v > parts.back().max_val) return -1;

        // 1. BUSQUEDA DE PARTICIÓN CON SIMD
        size_t p_idx = find_partition_idx_simd(routers, (uint64_t)v);
        
        // Validación extra por si acaso
        if (p_idx >= parts.size()) return -1;
        const Partition& p = parts[p_idx];

        // Si el valor buscado es mayor al max de esta partición encontrada
        // (puede pasar en casos borde o si todos son menores), no está.
        if (v > p.max_val) return -1;

        // 2. Búsqueda Binaria Local (Igual que antes)
        size_t L = 0, R = p.count;
        while (L < R) {
            size_t mid = L + (R - L) / 2;
            Value val_mid = p.get(mid);
            if (val_mid < v) L = mid + 1;
            else if (val_mid > v) R = mid;
            else return (std::ptrdiff_t)(p.start_index + mid); // Encontrado
        }

        return -1;
    }

    // Info
    size_t size() const {
        size_t s = 0;
        for (const auto &pair : buckets_) {
            // pair.second es el BucketGroup
            const auto &parts = pair.second.parts;
            for (const auto &p : parts) s += p.count;
        }
        return s;
    }

    size_t size_in_bytes() const {
        size_t total = 0;
        for (const auto &pair : buckets_) {
            const auto &group = pair.second;
            
            // 1. Memoria de las particiones (Data cruda)
            for (const auto &p : group.parts) {
                total += p.size_bytes();
            }
            
            // 2. Memoria de los vectores estructurales
            // Vector de particiones
            total += group.parts.capacity() * sizeof(Partition);
            
            // Vector de Routers (NUEVO)
            total += group.routers.capacity() * sizeof(uint64_t);
        }
        return total + sizeof(*this); 
    }
    void debug_print() const {
        std::cout << "SuccintArraySIMD Stats:... " << size() << " elements.\n";
        for (const auto &pair : buckets_) {
            std::cout << " Byte Width " << (int)pair.first << ": " << pair.second.parts.size() << " partitions\n";
            int p_id = 0;
            for (const auto &p : pair.second.parts) {
                std::cout << "   [Part " << p_id++ << "] " << p.count << "/" << p.capacity 
                          << " (Max: " << p.max_val << ")\n";
                        if (p.count < 10)
                        for (size_t i = 0; i < p.count; ++i) {
                            std::cout << "      Value[" << i << "] = " << p.get(i) << "\n";
                        }
            }
        }
    }
    /*void debug_print() const {
        std::cout << "SuccintArraySIMD Stats: " << size() << " elements.\n";
        for (const auto &pair : buckets_) {
            std::cout << " Byte Width " << (int)pair.first << ": " << pair.second.size() << " partitions\n";
            int p_id = 0;
            for (const auto &p : pair.second) {
                std::cout << "   [Part " << p_id++ << "] " << p.count << "/" << p.capacity 
                          << " (Max: " << p.max_val << ")\n";
                        if (p.count < 10)
                        for (size_t i = 0; i < p.count; ++i) {
                            std::cout << "      Value[" << i << "] = " << p.get(i) << "\n";
                        }
            }
        }
    }*/
    private:
    void update_offsets_from(uint8_t width, size_t part_idx) {
        auto it_bucket = buckets_.find(width);
        if (it_bucket == buckets_.end()) return;

        auto &parts = it_bucket->second.parts; // <--- CAMBIO AQUI
        
        if (part_idx >= parts.size()) return;

        size_t accumulated = parts[part_idx].start_index + parts[part_idx].count;

        for (size_t i = part_idx + 1; i < parts.size(); ++i) {
            parts[i].start_index = accumulated;
            accumulated += parts[i].count;
        }

        auto it_next = std::next(it_bucket);
        for (; it_next != buckets_.end(); ++it_next) {
            for (auto &p : it_next->second.parts) { // <--- CAMBIO AQUI
                p.start_index = accumulated;
                accumulated += p.count;
            }
        }
    }

    // RADIX SORT OPTIMIZADO para Partition
    static void radixSort(std::vector<T>& arr, uint8_t num_bytes) {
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

};