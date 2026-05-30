#pragma once

#include <vector>
#include <cstdint>
#include <map>
#include <iostream>
#include <algorithm>
#include <cstring> // memcpy, memmove
#include <cmath>   // sqrt
#include <stdexcept>


template <typename T>

class SuccintArraysqrt {
    //static_assert(std::is_unsigned<T>::value, "T debe ser unsigned.");
    //static_assert(std::is_integral<T>::value,"T debe ser entero.");
private:
    using Value = T;
    // =========================================================
    // STRUCT PARTITION: Gestión manual de memoria cruda
    // =========================================================
    struct Partition {
        uint8_t* data = nullptr; // Puntero al arreglo de bytes
        size_t count = 0;      // Elementos lógicos (usados)
        size_t capacity = 0;   // Capacidad física (slots)
        uint8_t width = 0;       // Ancho en bytes de cada elemento
        size_t start_index = 0;
        Value max_val{};    // Router: Valor máximo en esta partición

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
    // MIEMBROS DE SuccintArraysqrt
    // =========================================================
    
    // Mapa: Ancho de byte -> Lista de Particiones
    std::array<std::vector<Partition>, 33> buckets_;
    // Modificación en SuccintArraysqrt.hpp dentro de la clase, sección private:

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

public:
    constexpr static double OVERHEAD_FACTOR = 0.10; 

    SuccintArraysqrt() = default;
 
    // CONSTRUCTOR desde vector: Construye particiones, llena sucio y ordena al final
    SuccintArraysqrt(const std::vector<Value> &items, double overhead_factor = OVERHEAD_FACTOR,bool mode = 0) {
        // 1. Contar frecuencias
        //std::map<uint8_t, size_t> counts;
        if (items.empty()) return; // Manejar caso vacío
        std::array<size_t, 33> counts = {};
        for (const auto &v : items) counts[bytes_needed_for_value(v)]++;

        // 2. Crear estructura de particiones (Esqueleto)
        //std::map<uint8_t, size_t> current_part_idx;
        std::array<size_t, 33> current_part_idx = {};

        //for (auto const& [bytes, total_count] : counts) {
        for (uint8_t bytes = 1; bytes <= 32; ++bytes) {
            size_t total_count = counts[bytes];
            if (total_count == 0) continue;
            
            size_t num_parts;
            size_t S;
            if (mode == 1){
                num_parts =std::max(1UL, (size_t)std::log2(total_count));

                //  Calcular el tamaño S de cada partición en base al número de partes
                //S = Techo(total_count / num_parts)
                S = (total_count + num_parts - 1) / num_parts;
            } else{
                // S = sqrt(N) para balancear
                S = std::max(1UL, (size_t)std::sqrt(total_count));
                num_parts = (total_count + S - 1) / S;
            }

            for (size_t i = 0; i < num_parts; ++i) {
                // Cálculo de capacidad inicial + overhead
                size_t items_in_part = std::min(S, total_count - (i * S));
                size_t cap = std::max(items_in_part + (size_t)(items_in_part * overhead_factor), items_in_part + 1);
                buckets_[bytes].emplace_back(cap, bytes);
            }
            current_part_idx[bytes] = 0;
        }

        // 3. Llenar secuencialmente (Sin orden)
        for (const auto &v : items) {
            uint8_t b = bytes_needed_for_value(v);
            auto &parts = buckets_[b];
            if(parts.empty()) continue; // Debería ser raro, pero por seguridad
            size_t &idx = current_part_idx[b];

            // Si la partición actual se llenó (lógicamente, no completa), avanzar
            if (parts[idx].is_full()) {
                if (idx < parts.size() - 1) idx++;
                else {
                    // en caso de overflow no calculado, resize de emergencia
                    size_t new_cap = std::max(parts[idx].capacity * 2, parts[idx].capacity + 4);
                    parts[idx].resize(new_cap);
                }
            }
            
            Partition &p = parts[idx];
            p.set(p.count, v);
            p.count++;
        }

        // 4. Ordenar la particion  y establecer max_val
        this->sort(overhead_factor);
    }

    // --- ORDENAR Y DISTRIBUIR ---
    void sort(double overhead_factor) {
        // 1. Contador global para el offset absoluto
        size_t current_global_offset = 0; 
        std::vector<Value> buffer; // 1. Declarar afuera

        //for (auto &pair : buckets_) {
        //    uint8_t width = pair.first;
        //    auto &parts = pair.second;
        //    if (parts.empty()) continue;
            // A. Recolectar todo a un buffer temporal
        //    size_t total_items = 0;
        //    for(const auto &p : parts) total_items += p.count;
        for (uint8_t width = 1; width <= 32; ++width) {
            auto &parts = buckets_[width];
            if (parts.empty()) continue;
            size_t total_items = 0;
            for(const auto &p : parts) total_items += p.count;
            buffer.clear(); // 2. Limpiar (mantiene la capacidad si es suficiente)
            if (buffer.capacity() < total_items) {
                buffer.reserve(total_items); // Solo realoca si crece
            }

            for(const auto &p : parts) {

                for(size_t i = 0; i < p.count; ++i) buffer.push_back(p.get(i));
            }

            // B. Ordenar
            radixSort(buffer, width);

            // C. Redistribuir en las particiones existentes
            size_t global_idx_buffer = 0; // Índice para leer del buffer local
            
            for(auto &p : parts) {
                // --- CAMBIO CLAVE AQUÍ ---
                // Asignamos el inicio absoluto de esta partición antes de llenarla
                p.start_index = current_global_offset;
                // -------------------------

                size_t original_count = p.count; 
                if (original_count == 0 && global_idx_buffer < total_items) original_count = 1; 

                p.count = 0;
                
                // Llenar partición
                while(global_idx_buffer < total_items && p.count < p.capacity) {
                    p.set(p.count, buffer[global_idx_buffer]);
                    p.count++;
                    global_idx_buffer++;
                    
                    if (p.count >= p.capacity - (p.capacity * overhead_factor / 2)) break;
                }

                // Actualizar Router
                if (p.count > 0) p.max_val = p.get(p.count - 1);
                else p.max_val = 0;

                // --- CAMBIO CLAVE AQUÍ ---
                // Sumamos lo que acabamos de meter al contador global
                current_global_offset += p.count;
                // -------------------------
            }
            while (!parts.empty() && parts.back().count == 0) {
                parts.pop_back(); 
            }
        }
    }
    // CONSTRUCTOR DE CONVERSION
    template<typename U>
    SuccintArraysqrt(const SuccintArraysqrt<U>& other) {
        for(const auto& pair : other.buckets()) {
            uint8_t width = pair.first;
            const auto& other_parts = pair.second;
            auto& new_parts = buckets_[width];

            for (const auto& p : other_parts) {
                Partition new_p(p.capacity, p.width);
                new_p.count = p.count;
                new_p.start_index = p.start_index;
                new_p.max_val = p.max_val;

                if (p.data) {
                    new_p.data = new uint8_t[p.capacity * p.width];
                    std::memcpy(new_p.data, p.data, p.capacity * p.width);
                }
                new_parts.push_back(std::move(new_p));
            }
        }
        
    }


    // --- LOOKUP ---
    Value lookup(size_t index) const {
        size_t accumulated = 0;
        //for (const auto &pair : buckets_) {
        //    for (const auto &p : pair.second) {
        for (uint8_t width = 1; width <= 32; ++width) {
            const auto &parts = buckets_[width];
            for (const auto &p : parts) {
                if (index < accumulated + p.count) {
                    return p.get(index - accumulated);
                }
                accumulated += p.count;
            }
        }
        throw std::out_of_range("Índice global fuera de rango");
    }
    void delete_at(size_t index) {
        size_t accumulated = 0;
        for (auto &pair : buckets_) {
            for (auto &p : pair.second) {
                if (index < accumulated + p.count) {
                    p.erase_at(index - accumulated);
                    return;
                }
                accumulated += p.count;
            }
        }
        throw std::out_of_range("Índice global fuera de rango");
     }
    // --- INSERT OPTIMIZADO O(S) ---
    void insert(Value v) {
        uint8_t b = bytes_needed_for_value(v);
        auto &parts = buckets_[b];

        // 1. Encontrar Partición adecuada (Router)
        // Buscamos la primera partición donde max_val >= v
        size_t p_idx = 0;
        bool found = false;
        
        if (!parts.empty()) {
            // Busqueda lineal sobre los headers (rápido, son pocos)
            for (; p_idx < parts.size(); ++p_idx) {
                // Si v es menor que el max de la partición, o si es la última partición
                if (v <= parts[p_idx].max_val) {
                    found = true;
                    break;
                }
            }
            if (!found) p_idx = parts.size() - 1; // Va en la última si es mayor a todos
        } else {
            // Crear primera partición si no existe
            parts.emplace_back(4, b); 
            p_idx = 0;
            
            // --- CORRECCIÓN ---
            // Si es la primera partición de este bucket, calcular su offset inicial
            // basado en el final del bucket anterior.
            size_t prev_offset = 0;

            // buscar bucket anterior no vacío
            for (int prev_b = b - 1; prev_b >= 1; --prev_b) {
                const auto &prev_parts = buckets_[prev_b];
                if (!prev_parts.empty()) {
                    const auto &last_p = prev_parts.back();
                    prev_offset = last_p.start_index + last_p.count;
                    break;
                }
            }
            parts[0].start_index = prev_offset;
                }

        Partition &target = parts[p_idx];

        // 2. Gestionar Capacidad (Resize si lleno)
        if (target.is_full()) {
            size_t extra = (size_t)(target.capacity * OVERHEAD_FACTOR);
            if (extra == 0) extra = 1;
            target.resize(target.capacity + extra);
        }

        // 3. Inserción Ordenada Local (Insertion Sort usando memmove implícito)
        // Buscar posición dentro de la partición
        size_t i = 0;
        // Optimización: Si v es mayor que max_val, va al final directo
        if (target.count > 0 && v > target.max_val) {
            i = target.count;
        } else {
            // Búsqueda lineal o binaria local
            while (i < target.count && target.get(i) < v) {
                i++;
            }
        }

        target.insert_at(i, v);
        
        // Actualizar max_val
        if (target.count > 0) target.max_val = target.get(target.count - 1);
        update_offsets_from(b, p_idx);
    }

    // --- ERASE (ELIMINAR) ---
    void delete_value(Value v) {
    uint8_t b = bytes_needed_for_value(v);

    auto &parts = buckets_[b];
    if (parts.empty()) return;

    //if (bbsearch(v) == -1) return;

    for (size_t p_idx = 0; p_idx < parts.size(); ++p_idx) {
        auto &p = parts[p_idx];

        if (p.count == 0) continue;
        if (v > p.max_val) continue;
        if (v < p.get(0)) return;

        size_t L = 0, R = p.count;

        while (L < R) {
            size_t mid = L + (R - L) / 2;
            if (p.get(mid) < v) L = mid + 1;
            else R = mid;
        }

        if (L < p.count && p.get(L) == v) {

            p.erase_at(L);

            if (p.count > 0 && L == p.count)
                p.max_val = p.get(p.count - 1);

            if (p.count > 0) {
                update_offsets_from(b, p_idx);
            } else {
                size_t start_of_deleted = p.start_index;

                parts.erase(parts.begin() + p_idx);

                if (p_idx < parts.size()) {
                    parts[p_idx].start_index = start_of_deleted;
                    update_offsets_from(b, p_idx);
                } else {
                    if (p_idx > 0) {
                        update_offsets_from(b, p_idx - 1);
                    } else {
                        size_t accumulated = start_of_deleted;

                        for (uint8_t next_b = b + 1; next_b <= 32; ++next_b) {
                            auto &next_parts = buckets_[next_b];

                            for (auto &next_p : next_parts) {
                                next_p.start_index = accumulated;
                                accumulated += next_p.count;
                            }
                        }
                    }
                }
            }
            return;
        }
    }
}

    // --- SEARCH BINARIA OPTIMIZADA ---
    std::ptrdiff_t bbsearch(Value v) const {
        uint8_t b = bytes_needed_for_value(v);
        
        // 1. Verificar si existe el bucket
        //auto it_bucket = buckets_.find(b);
        //if (it_bucket == buckets_.end()) return -1;
        
        //const auto &parts = it_bucket->second;
        const auto &parts = buckets_[b];
        if (parts.empty()) return -1;

        // 2. Chequeo rápido de límites globales
        if (v > parts.back().max_val) return -1;

        // ---------------------------------------------------------
        // OPTIMIZACIÓN 1: Encontrar Partición en O(log P)
        // ---------------------------------------------------------
        auto it_part = std::lower_bound(parts.begin(), parts.end(), v, 
            [](const Partition& p, Value val) {
                return p.max_val < val; 
            });

        if (it_part == parts.end()) return -1;

        const Partition& p = *it_part;

        // ---------------------------------------------------------
        // OPTIMIZACIÓN 2: Búsqueda Binaria Local en O(log S)
        // ---------------------------------------------------------
        size_t L = 0;
        size_t R = p.count;
        size_t local_idx = SIZE_MAX; 

        while (L < R) {
            size_t mid = L + (R - L) / 2;
            Value val_mid = p.get(mid);
            if (val_mid < v) {
                L = mid + 1;
            } else if (val_mid > v) {
                R = mid;
            } else {
                local_idx = mid; // ¡Encontrado!
                break; 
            }
        }

        if (local_idx == SIZE_MAX) return -1;

        // ---------------------------------------------------------
        // OPTIMIZACIÓN 3: Cálculo de Offset O(1)
        // ---------------------------------------------------------
        // ¡Magia! Ya no hay bucles. Solo una suma simple.
        return (std::ptrdiff_t)(p.start_index + local_idx);
    }

    //funcion para devolver overhead al 0.10 en caso de insert o delete masivos
    void resize_overhead(double overhead= OVERHEAD_FACTOR){
        // Recolectar todos los elementos en un vector temporal
        std::vector<Value> all_elements;
        // Sugerencia: reserva memoria para evitar realojamientos
        all_elements.reserve(this->size()); 

        for (auto &pair : buckets_) {
            for (auto &p : pair.second) {
                for (size_t i = 0; i < p.count; ++i) {
                    // Usamos std::move para transferir el valor sin copiarlo
                    all_elements.push_back(std::move(p.get(i)));
                }
            }
        }
        // Limpiar la estructura actual
        buckets_.clear();

        // Reconstruir desde el vector con el nuevo overhead
        *this = SuccintArraysqrt(all_elements, overhead);
    }


    // Info
    size_t size() const {
        size_t s = 0;
        //for (const auto &pair : buckets_) {
        //    for (const auto &p : pair.second) s += p.count;
       // }
       for (uint8_t width = 1; width <= 32; ++width) {
            const auto &parts = buckets_[width];
            for (const auto &p : parts) s += p.count;
        }
        return s;
    }

    size_t size_in_bytes() const {
        size_t total = 0;
        //for (const auto &pair : buckets_) {
        //    for (const auto &p : pair.second) total += p.size_bytes();
        for (uint8_t width = 1; width <= 32; ++width) {
            const auto &parts = buckets_[width];
            for (const auto &p : parts) total += p.size_bytes();
        }
        return total + sizeof(*this); // Aprox
    }

    size_t size_in_bytes_exact() const {
        size_t total = 0;
        //for (const auto &pair : buckets_) {
        //    for (const auto &p : pair.second) total += p.size_bytes();
        for (uint8_t width = 1; width <= 32; ++width) {
            const auto &parts = buckets_[width];
            for (const auto &p : parts) total += p.count * p.width;
        }
        return total;
    }

    //auto& buckets() const {
    //    return buckets_;
    //}
    const auto& buckets() const {
        return buckets_;
    }

    void debug_print() const {
        std::cout << "SuccintArraysqrt Stats: " << size() << " elements.\n";
        //for (const auto &pair : buckets_) {
        //    std::cout << " Byte Width " << (int)pair.first << ": " << pair.second.size() << " partitions\n";
        //    int p_id = 0;
        //    for (const auto &p : pair.second) {
        for (size_t width = 0; width < buckets_.size(); ++width) {
            const auto& parts = buckets_[width];
            if (parts.empty()) continue; // Ignorar buckets vacíos (el map no los tenía)
            
            std::cout << " Byte Width " << (int)width << ": " << parts.size() << " partitions\n";
            int p_id= 0;
            for (const auto &p : parts) {
                std::cout << "   [Part " << p_id++ << "] " << p.count << "/" << p.capacity 
                          << " (Max: " << p.max_val << ")\n";
                        if (p.count < 10)
                        for (size_t i = 0; i < p.count; ++i) {
                            std::cout << "      Value[" << i << "] = " << p.get(i) << "\n";
                        }
            }
        }
    }
 
    void debug_print_partitions() const {
        //for (const auto &pair : buckets_) {
            //std::cout << " Byte Width " << (int)pair.first << ":\n";
            //int p_id = 0;
            //std::cout << "   Total Partitions: " << pair.second.size() << "\n";
            //std::cout << "Max: " << pair.second.back().max_val << "\n  ";
            
        //}
        for (size_t width = 0; width < buckets_.size(); ++width) {
            const auto& parts = buckets_[width];
            if (parts.empty()) continue; // Ignorar buckets vacíos (el map no los tenía)
            
            std::cout << " Byte Width " << (int)width << ":\n";
            int p_id= 0;
            std::cout << "   Total Partitions: " << parts.size() << "\n";
            std::cout << "Max: " << parts.back().max_val << "\n  ";
        }
    }

    void debug_stats() const {
        size_t total_elements = size();
        size_t total_bytes = size_in_bytes();
        size_t exact_bytes = size_in_bytes_exact();
        //  es 0 si no hay elementos, para evitar división por cero
        if(total_elements == 0) {
            std::cout << "Total Elements: 0\n";
            std::cout << "Total Size con espacio extra (Bytes): " << total_bytes << "\n";
            std::cout << "Total Size exacta (Bytes): " << exact_bytes << "\n";
            return;
        }
        double bits_per_element = (exact_bytes * 8.0) / total_elements;
        std::cout << "Total Elements: " << total_elements << "\n";
        std::cout << "Total Size con espacio extra (Bytes): " << total_bytes << "\n";
        std::cout << "Total Size exacta (Bytes): " << exact_bytes << "\n";
        std::cout << "Bits per Element: " << bits_per_element << "\n";
        std::cout << "Bytes per Element: " << bits_per_element / 8.0 << "\n";
    }
     

    private:
    void update_offsets_from(uint8_t width, size_t part_idx) {
        auto &parts = buckets_[width];
        if (parts.empty()) return;

        // Validación
        if (part_idx >= parts.size()) return;

        // Punto de partida
        size_t accumulated = parts[part_idx].start_index + parts[part_idx].count;

        // 1. Actualizar resto del bucket actual
        for (size_t i = part_idx + 1; i < parts.size(); ++i) {
            parts[i].start_index = accumulated;
            accumulated += parts[i].count;
        }

        // 2. Propagar a buckets siguientes
        for (uint8_t next_w = width + 1; next_w <= 32; ++next_w) {
            auto &next_parts = buckets_[next_w];

            for (auto &p : next_parts) {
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
