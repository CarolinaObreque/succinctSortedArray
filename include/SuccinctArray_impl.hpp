#pragma once


#include "Utils.hpp"
#include "SuccinctArray.hpp"


template <typename T>
SuccinctArray<T>::SuccinctArray(const std::vector<T>& items, double overhead_factor , double k, PartitionStrategy strategy) {
    // 1. Contar frecuencias
    //std::map<uint8_t, size_t> counts;
    if (items.empty()) return; // Manejar caso vacío
        std::array<size_t, MAX_BYTES + 1> counts = {};
        for (const auto &v : items) counts[utils::bytes_needed_for_value(v)]++;

        // 2. Crear estructura de particiones (Esqueleto)
        //std::map<uint8_t, size_t> current_part_idx;
        std::array<size_t, MAX_BYTES + 1> current_part_idx = {};

        //for (auto const& [bytes, total_count] : counts) {
        for (uint8_t bytes = 1; bytes <= MAX_BYTES; ++bytes) {
            size_t total_count = counts[bytes];
            if (total_count == 0) continue;
            
            size_t num_parts = 0;
            size_t S = 0;
            /*if (mode == 1){
                num_parts =std::max(1UL, (size_t)std::log2(total_count));

                //  Calcular el tamaño S de cada partición en base al número de partes
                //S = Techo(total_count / num_parts)
                S = (total_count + num_parts - 1) / num_parts;
            } else{
                // S = sqrt(N) para balancear
                S = std::max(1UL, (size_t)std::sqrt(total_count));
                num_parts = (total_count + S - 1) / S;
            }*/
            
            switch (strategy) {
            case PartitionStrategy::SQRT:
                S = std::max((size_t)1, (size_t)(k * std::sqrt(total_count)));
                num_parts = (total_count + S - 1) / S;
                break;

            case PartitionStrategy::LOG2:
                S = std::max((size_t)1, (size_t)(k * std::log2(total_count)));
                num_parts = (total_count + S - 1) / S;
                break;

            case PartitionStrategy::LOG10:
                S = std::max((size_t)1, (size_t)(k * std::log10(total_count)));
                num_parts = (total_count + S - 1) / S;
                break;

            // Calcular el tamaño S de cada partición en base al número de partes
            case PartitionStrategy::N_OVER_LOG2:    
            case PartitionStrategy::N_OVER_LOG10:
                if (strategy == PartitionStrategy::N_OVER_LOG2) num_parts = std::max((size_t)1, (size_t)(k * std::log2(total_count)));
                else num_parts = std::max((size_t)1, (size_t)(k * std::log10(total_count)));
        
                S = (total_count + num_parts - 1) / num_parts; 
                break;
            case PartitionStrategy::LINEAR:
                S = k;
                num_parts = (total_count + S - 1) / S;
                break;
            case PartitionStrategy::N_OVER_K:
                num_parts = std::max((size_t)1, (size_t)(total_count / k));
                S = (total_count + num_parts - 1) / num_parts; 
                break;
            case PartitionStrategy::CBRT:
                S = std::max((size_t)1, (size_t)(k * std::cbrt(total_count)));
                num_parts = (total_count + S - 1) / S;
                break;
        }


            for (size_t i = 0; i < num_parts; ++i) {
                // Cálculo de capacidad inicial + overhead
                size_t items_in_part = std::min(S, total_count - (i * S));
                size_t cap = std::max(items_in_part + (size_t)(items_in_part * overhead_factor), items_in_part + 1);
                buckets_[bytes].emplace_back(cap, bytes);
            }
            current_part_idx[bytes] = 0;
            bucket_target_size_[bytes] = S;
        }

        // 3. Llenar secuencialmente (Sin orden)
        for (const auto &v : items) {
            uint8_t b = utils::bytes_needed_for_value(v);
            auto &parts = buckets_[b];
            if(parts.empty()) continue; // Debería ser raro, pero por seguridad
            size_t &idx = current_part_idx[b];

            // Si la partición actual se llenó (lógicamente, no completa), avanzar
            if (parts[idx].count >= bucket_target_size_[b]) {
            //if (parts[idx].is_full()) {
                if (idx < parts.size() - 1) idx++;
                else {
                    // en caso de overflow no calculado, resize de emergencia
                    size_t new_cap = std::max(parts[idx].capacity * 2, parts[idx].capacity + 4);
                    parts[idx].resize(new_cap);
                }
            }
            
            Partition<T> &p = parts[idx];
            p.set(p.count, v);
            p.count++;
        }
        
        // 4. Ordenar la particion  y establecer max_val
        this->sort(overhead_factor);
    }

template<typename T>
template<typename U>
SuccinctArray<T>::SuccinctArray(const SuccinctArray<U>& other) { 
    bucket_target_size_ = other.target_sizes();
    for (uint8_t width = 1; width <= MAX_BYTES; ++width) {
        const auto& other_parts = other.buckets()[width];
        auto& new_parts = buckets_[width];

        for (const auto& p : other_parts) {
            Partition<T> new_p(p.capacity, p.width);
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


template<typename T>
SuccinctArray<T>::SuccinctArray(ulong* X, ulong n, uint8_t b, double overhead_factor, double k, PartitionStrategy strategy){
    if (n == 0) return;

    std::array<size_t, MAX_BYTES + 1> counts = {};
    std::array<size_t, MAX_BYTES + 1> current_part_idx = {};

    // =====================================================
    // 1. PRIMER PASO: solo contar (sin almacenar)
    // =====================================================

    for (ulong i = 0; i < n; i++) {
        T value = utils::decode_bitstream<T>(X, i, b);
        uint8_t bytes = utils::bytes_needed_for_value(value);
        counts[bytes]++;
    }

    // =====================================================
    // 2. CREAR BUCKETS (igual que constructor vector)
    // =====================================================

    for (uint8_t bytes = 1; bytes <= MAX_BYTES; ++bytes) {

        size_t total_count = counts[bytes];
        if (total_count == 0) continue;

        size_t num_parts = 0;
        size_t S = 0;

        switch (strategy) {
            case PartitionStrategy::SQRT:
                S = std::max((size_t)1, (size_t)(k * std::sqrt(total_count)));
                num_parts = (total_count + S - 1) / S;
                break;

            case PartitionStrategy::LOG2:
                S = std::max((size_t)1, (size_t)(k * std::log2(total_count)));
                num_parts = (total_count + S - 1) / S;
                break;

            case PartitionStrategy::LOG10:
                S = std::max((size_t)1, (size_t)(k * std::log10(total_count)));
                num_parts = (total_count + S - 1) / S;
                break;

            case PartitionStrategy::N_OVER_LOG2:    
            case PartitionStrategy::N_OVER_LOG10:
                if (strategy == PartitionStrategy::N_OVER_LOG2) num_parts = std::max((size_t)1, (size_t)(k * std::log2(total_count)));
                else num_parts = std::max((size_t)1, (size_t)(k * std::log10(total_count)));
        
                S = (total_count + num_parts - 1) / num_parts; 
                break;
            case PartitionStrategy::LINEAR:
                S = k;
                num_parts = (total_count + S - 1) / S;
                break;
            
        }
        

        for (size_t i = 0; i < num_parts; ++i) {

            size_t items_in_part =
                std::min(S, total_count - (i * S));

            size_t cap =
                std::max(
                    items_in_part +
                    (size_t)(items_in_part * overhead_factor),
                    items_in_part + 1
                );

            buckets_[bytes].emplace_back(cap, bytes);
        }

        current_part_idx[bytes] = 0;
        bucket_target_size_[bytes] = S;
    }

    // =====================================================
    // 3. SEGUNDO PASO:  (INSERT DIRECTO)
    // =====================================================

    std::array<size_t, MAX_BYTES + 1> inserted = {};

    for (ulong i = 0; i < n; i++) {

        T value = utils::decode_bitstream<T>(X, i, b);
        uint8_t bytes = utils::bytes_needed_for_value(value);
        auto &parts = buckets_[bytes];

        if (parts.empty()) continue;

        size_t &idx = current_part_idx[bytes];

        //Partition<T> &p = parts[idx];
        // avanzar si está lleno
        if (parts[idx].count >= bucket_target_size_[bytes]) {
        //if (parts[idx].is_full()) {

            if (idx < parts.size() - 1) {
                idx++;
            } else {
                size_t new_cap =
                    std::max(
                        parts[idx].capacity * 2,
                        parts[idx].capacity + 4
                    );

                parts[idx].resize(new_cap);
            }
        }
        Partition<T> &p = parts[idx];
        p.set(p.count, value);
        p.count++;
        inserted[bytes]++;
    }

    // =====================================================
    // 4. ORDEN FINAL (igual que tu diseño original)
    // =====================================================

    this->sort(overhead_factor);
}


// --- ORDENAR Y DISTRIBUIR ---
template <typename T>
void SuccinctArray<T>::sort(double overhead_factor) {
    // 1. Contador global para el offset absoluto
    size_t current_global_offset = 0; 
    std::vector<T> buffer; // 1. Declarar afuera

    //for (auto &pair : buckets_) {
    //    uint8_t width = pair.first;
    //    auto &parts = pair.second;
    //    if (parts.empty()) continue;
    // A. Recolectar todo a un buffer temporal
    //    size_t total_items = 0;
    //    for(const auto &p : parts) total_items += p.count;
    for (uint8_t width = 1; width <= MAX_BYTES; ++width) {
        auto &parts = buckets_[width];
        if (parts.empty()) continue;
        size_t total_items = 0;
        for(const auto &p : parts) total_items += p.count;
        
        
        /*buffer.clear(); // 2. Limpiar (mantiene la capacidad si es suficiente)
        if (buffer.capacity() < total_items) {
            buffer.reserve(total_items); // Solo realoca si crece
        }

        for(const auto &p : parts) {

            for(size_t i = 0; i < p.count; ++i) buffer.push_back(p.get(i));
        }*/

        buffer.resize(total_items);
        // Recolectar
        T* buf_ptr = buffer.data();
        for (const auto &p :parts){
            size_t p_count = p.count;
            for (size_t i = 0; i < p_count; ++i) {
                // si p.get() retorna,, usa move si Tpermite
                *buf_ptr++ = p.get(i);
            }
        }
        // B. Ordenar (híbrido: radix para pocos bytes, std::sort para muchos)
        if (total_items <= 256){
            std::sort(buffer.begin(), buffer.end());
        }
        else if (width <= 8) {
            utils::radixSort(buffer, width);
        }else {
            utils::radixSortBig(buffer, width);}
        //    std::sort(buffer.begin(), buffer.end());

        // C. Redistribuir en las particiones existentes
        size_t global_idx_buffer = 0;
        size_t per_part = total_items / parts.size();
        size_t fill_remainder = total_items % parts.size();
        size_t part_fill_idx = 0;

        for(auto &p : parts) {
            p.start_index = current_global_offset;

            size_t fill_target = per_part + (part_fill_idx < fill_remainder ? 1 : 0);
            // Asegurar capacidad suficiente
            if (fill_target > p.capacity) {
                p.resize(fill_target + std::max<size_t>((size_t)(fill_target * overhead_factor), 1));
            }
            
            // 2. Llenar partición con for predictivo (Sin chequeo de límites lentos)
                // Tomamos el bloque directo desde el buffer
                const T* src_buffer = &buffer[global_idx_buffer];
                for(size_t i = 0; i < fill_target; ++i) {
                    p.set(i, std::move(src_buffer[i])); 
                }
                
                p.count = fill_target;
                
                if (p.count > 0) p.max_val = p.get(p.count - 1);
    
                current_global_offset += p.count;
                global_idx_buffer += fill_target;
                part_fill_idx++;
        }
            /*p.count = 0;

            // Llenar partición
            while(global_idx_buffer < total_items && p.count < fill_target) {
                p.set(p.count, buffer[global_idx_buffer]);
                p.count++;
                global_idx_buffer++;
            }

            // Actualizar Router
            if (p.count > 0) p.max_val = p.get(p.count - 1);

            current_global_offset += p.count;
            part_fill_idx++;
        }*/
        while (!parts.empty() && parts.back().count == 0) {
            parts.pop_back();
        }
        // Actualizar target size del bucket
        if (!parts.empty()) {
            bucket_target_size_[width] = (total_items + parts.size() - 1) / parts.size();
        }
    }
    
}







/// --- Operaciones---

// LOOKUP 
template<typename T>
T SuccinctArray<T>::lookup(size_t index) const {
    for (uint8_t b = 1; b <= MAX_BYTES; ++b) {
        const auto &parts = buckets_[b];

        if (parts.empty()) continue; 
        // Si el índice está completamente fuera del rango global de este bucket, lo saltamos.
        if (index < parts.front().start_index || index >= parts.back().start_index + parts.back().count) {
            continue; 
        }

        // Búsqueda binaria sobre los star_index apra devolver el elemento estrictamente mayor o igual al indice buscado
        auto it = std::upper_bound(parts.begin(), parts.end(), index,
            [](size_t idx, const auto &p) {
                return idx < p.start_index;
            });

        if (it != parts.begin()) {
            auto prev_it = std::prev(it); 
            
            if (index < prev_it->start_index + prev_it->count) {
                return prev_it->get(index - prev_it->start_index);
            }
        }
    }

    throw std::out_of_range("Index out of bounds");
}
 
// INSERT 
template<typename T>
void SuccinctArray<T>::insert(T v) {
    uint8_t b = utils::bytes_needed_for_value(v);
    auto &parts = buckets_[b];

    // 1. Router (sin cambios)
    size_t p_idx = 0;
    if (!parts.empty()) {
        auto it = std::lower_bound(parts.begin(), parts.end(), v,
            [](const Partition<T>& p, T val) { return p.max_val < val; });
        p_idx = (it != parts.end()) ? std::distance(parts.begin(), it) : parts.size() - 1;
    } else {
        // Capacidad inicial razonable para evitar micro-resizing O(N²)
        size_t init_cap = DEFAULT_PARTITION_SIZE + std::max<size_t>((size_t)(DEFAULT_PARTITION_SIZE * OVERHEAD_FACTOR), 1);
        parts.emplace_back(init_cap, b);
        p_idx = 0;
        bucket_target_size_[b] = DEFAULT_PARTITION_SIZE;
        size_t prev_offset = 0;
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

    // 2. Gestionar capacidad (scope propio, target no sobrevive fuera de aquí)
    {
        Partition<T> &target = parts[p_idx];
        if (target.is_full()) {
            size_t extra = (size_t)(target.capacity * OVERHEAD_FACTOR);
            extra = std::max<size_t>(extra, 4); // Mínimo 4 slots para evitar micro-resizing
            target.resize(target.capacity + extra);
        }
    }

    // 3. Inserción ordenada local
    {
        Partition<T> &target = parts[p_idx];
        size_t i = 0;
        if (target.count > 0 && v > target.max_val) {
            i = target.count;
        } else {
            while (i < target.count && target.get(i) < v) i++;
        }
        target.insert_at(i, v);
    }

    // 4. Split si la partición superó el umbral 
    const size_t K = std::max<size_t>(bucket_target_size_[b], 1);

    if (parts[p_idx].count >= 2 * K) {
        Partition<T> &target = parts[p_idx];
        size_t mid = target.count / 2;
        size_t elements_to_move = target.count - mid;
        // CÁLCULO SEGURO PARA EL COMPILADOR
        size_t extra_cap = 0;
        if (OVERHEAD_FACTOR > 0) {
            extra_cap = static_cast<size_t>(elements_to_move * OVERHEAD_FACTOR);
        }
        size_t new_cap = elements_to_move + std::max<size_t>(extra_cap, 1);

        Partition<T> new_part(new_cap, b);

        for (size_t j = 0; j < elements_to_move; ++j) {
            new_part.insert_at(j, target.get(mid + j));
        }

        target.count = mid;
        target.max_val = (mid > 0) ? target.get(mid - 1) : T{};
        new_part.max_val = new_part.get(elements_to_move - 1);
        new_part.start_index = target.start_index + mid;

        // A partir de aquí target y parts[p_idx] pueden estar invalidados por el reallocate
        parts.insert(parts.begin() + p_idx + 1, std::move(new_part));
    } else {
        Partition<T> &target = parts[p_idx];
        if (target.count > 0) target.max_val = target.get(target.count - 1);
    }

    update_offsets_from(b, p_idx);
}
/*template<typename T>
void SuccinctArray<T>::insert(T v) {
    uint8_t b = utils::bytes_needed_for_value(v);
    auto &parts = buckets_[b];

    // 1. Encontrar Partición adecuada (Router)
    // Buscamos la primera partición donde max_val >= v
    size_t p_idx = 0;
    bool found = false;
        
    if (!parts.empty()) {
        // Busqueda lineal sobre los headers (rápido, son pocos)
        /for (; p_idx < parts.size(); ++p_idx) {
            // Si v es menor que el max de la partición, o si es la última partición
            if (v <= parts[p_idx].max_val) {
                found = true;
                break;
            }
        }
        if (!found) p_idx = parts.size() - 1; // Va en la última si es mayor a todos
        // Búsqueda binaria sobre max_val de las particiones
        auto it = std::lower_bound(parts.begin(), parts.end(), v, 
            [](const Partition<T>& p, T val) {
                return p.max_val < val; 
            });
        if (it != parts.end()) {
            p_idx = std::distance(parts.begin(), it);
            found = true;
        } else {
            p_idx = parts.size() - 1; // Va en la última si es mayor a todos
        }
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

    Partition<T> &target = parts[p_idx];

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
    // 4. Lógica de División (Split)
    const size_t K = 1024; // Define aquí tu K (idealmente una constante de la clase)
    
    if (target.count >= 2 * K) {
        // Crear la nueva partición hermana (heredando la capacidad y el tamaño de byte)
        Partition<T> new_part(target.capacity, b); 
        
        size_t mid = target.count / 2;
        size_t elements_to_move = target.count - mid;

        // Mover la mitad superior a la nueva partición. 
        // OPTIMIZACIÓN RECOMENDADA: Implementar un método 'split_from' o usar memmove 
        // dentro de la clase Partition en lugar de este bucle for.
        for (size_t j = 0; j < elements_to_move; ++j) {
            new_part.insert_at(j, target.get(mid + j));
        }

        // Actualizar metadatos de la partición original (target)
        target.count = mid;
        target.max_val = target.get(mid - 1);

        // Actualizar metadatos de la nueva partición
        new_part.max_val = new_part.get(elements_to_move - 1);
        new_part.start_index = target.start_index + mid;

        // Insertar la nueva partición en el vector de particiones justo después de la actual.
        // ¡CUIDADO!: Al hacer 'parts.insert', el vector podría reasignar memoria, 
        // lo que INVALIDARÁ la referencia 'target'. No debes usar 'target' después de esta línea.
        parts.insert(parts.begin() + p_idx + 1, std::move(new_part));
        
    } else {
        // Si no hubo split, solo actualizamos el max_val normalmente
        if (target.count > 0) {
            target.max_val = target.get(target.count - 1);
        }
    }
        
    // Actualizar max_val
    if (target.count > 0) target.max_val = target.get(target.count - 1);
    update_offsets_from(b, p_idx);
}*/

template<typename T>
void SuccinctArray<T>::erase_from_partition(uint8_t b, size_t p_idx, size_t local_idx){
    auto &parts = buckets_[b];
    auto &p = parts[p_idx];

    // Se borra el elemento
    p.erase_at(local_idx);

    // Caso 1: La partición se quedó vacía 
    if (p.count == 0) {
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
                for (uint8_t next_b = b + 1; next_b <= MAX_BYTES; ++next_b) {
                    auto &next_parts = buckets_[next_b];
                    for (auto &next_p : next_parts) {
                        next_p.start_index = accumulated;
                        accumulated += next_p.count;
                    }
                }
            }
        }
    } 
    // Caso 2: La partición sigue con elementos, solo hay que actualizar max_val y offsets
    else {
        // Actualizar max_val si el borrado fue en el último elemento
        if (local_idx == p.count) {
            p.max_val = p.get(p.count - 1);
        }
        // Se actualizan offsets de esta partición y siguientes
        update_offsets_from(b, p_idx);
    }
}

// DELETE por posición
/*template<typename T>
void SuccinctArray<T>::delete_at(size_t index){
    for (uint8_t b = 1; b <= MAX_BYTES; ++b) {
        auto &parts = buckets_[b];
        for (size_t p_idx = 0; p_idx < parts.size(); ++p_idx) {
            auto &p = parts[p_idx];
            if (index < p.start_index)
                break;
            if (index < p.start_index + p.count) {
                size_t local_idx = index - p.start_index;
                erase_from_partition(b, p_idx, local_idx);
                return;
            }
        }
    }
    throw std::out_of_range("Index out of bounds");
}*/

template<typename T>
void SuccinctArray<T>::delete_at(size_t index) {
    for (uint8_t b = 1; b <= MAX_BYTES; ++b) {
        const auto &parts = buckets_[b];

        if (parts.empty()) continue; 
        // Si el índice está completamente fuera del rango global de este bucket, lo saltamos.
        if (index < parts.front().start_index || index >= parts.back().start_index + parts.back().count) {
            continue; 
        }

        // Búsqueda binaria sobre los star_index apra devolver el elemento estrictamente mayor o igual al indice buscado
        auto it = std::upper_bound(parts.begin(), parts.end(), index,
            [](size_t idx, const auto &p) {
                return idx < p.start_index;
            });

        if (it != parts.begin()) {
            auto prev_it = std::prev(it); 
            
            if (index < prev_it->start_index + prev_it->count) {
                //return prev_it->get(index - prev_it->start_index);
                erase_from_partition(b, std::distance(parts.begin(), prev_it), index - prev_it->start_index);
                return;
            }
        }
    }

    throw std::out_of_range("Index out of bounds");
}

// DELETE por valor
template<typename T>
void SuccinctArray<T>::delete_value(T v) {
    uint8_t b = utils::bytes_needed_for_value(v);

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

            erase_from_partition(b, p_idx, L);
            return;
        }
    }
}  

// Búsqueda binaria optimizada
template <typename T>
std::ptrdiff_t SuccinctArray<T>::bbsearch(T v) const {
    uint8_t b = utils::bytes_needed_for_value(v);
        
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
        [](const Partition<T>& p, T val) {
            return p.max_val < val; 
        });

    if (it_part == parts.end()) return -1;

    const Partition<T>& p = *it_part;

    // ---------------------------------------------------------
    // OPTIMIZACIÓN 2: Búsqueda Binaria Local en O(log S)
    // ---------------------------------------------------------
    size_t L = 0;
    size_t R = p.count;
    size_t local_idx = SIZE_MAX; 

    while (L < R) {
        size_t mid = L + (R - L) / 2;
        T val_mid = p.get(mid);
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
    // Solo una suma simple.
    return (std::ptrdiff_t)(p.start_index + local_idx);
}


template<typename T>
void SuccinctArray<T>::rebuild(double overhead_factor, double k, PartitionStrategy strategy) 
{
    // 2. Extraer elementos
    std::vector<T> all_elements;
    all_elements.reserve(this->size()); 

    for (auto &parts : buckets_) {
        for (auto &p : parts) {
            for (size_t i = 0; i < p.count; ++i) {
                all_elements.push_back(std::move(p.get(i)));
            }
        }
    }
    
    // 3. Limpiar
    for (auto &parts : buckets_) {
        parts.clear();
    }

    // 4. Reconstruir usando las variables de configuración de la clase
    // CUIDADO: En tu código pusiste `overhead` pero deberías usar tus variables de instancia
    *this = SuccinctArray(all_elements, overhead_factor, k, strategy);
}


/// Funciones de debug y estadísticas
template<typename T>
inline size_t SuccinctArray<T>::size() const {
    size_t s = 0;
        //for (const auto &pair : buckets_) {
        //    for (const auto &p : pair.second) s += p.count;
       // }
    for (uint8_t width = 1; width <= MAX_BYTES; ++width) {
        const auto &parts = buckets_[width];
        for (const auto &p : parts) s += p.count;
    }
    return s;
}

template<typename T>
inline size_t SuccinctArray<T>::capacity() const {
    size_t cap = 0;
    for (uint8_t width = 1; width <= MAX_BYTES; ++width) {
        const auto &parts = buckets_[width];
        for (const auto &p : parts) cap += p.capacity;
    }
    return cap;
}

template<typename T>
inline size_t SuccinctArray<T>::size_in_bytes() const {
        size_t total = 0;
        //for (const auto &pair : buckets_) {
        //    for (const auto &p : pair.second) total += p.size_bytes();
        for (uint8_t width = 1; width <= MAX_BYTES; ++width) {
            const auto &parts = buckets_[width];
            for (const auto &p : parts) total += p.total_bytes();
        }
        return total + sizeof(*this); // Aprox
    }

template<typename T>
inline size_t SuccinctArray<T>::size_in_items() const {
    size_t total = 0;
        //for (const auto &pair : buckets_) {
        //    for (const auto &p : pair.second) total += p.size_bytes();
    for (uint8_t width = 1; width <= MAX_BYTES; ++width) {
        const auto &parts = buckets_[width];
        for (const auto &p : parts) total += p.size_bytes();
    }
    return total;
}

//// FUnciones de debug
#ifndef NDEBUG
template<typename T>
void SuccinctArray<T>::debug_print() const {
    std::cout << "SuccinctArray Stats: " << size() << " elements.\n";
    //for (const auto &pair : buckets_) {
    //    std::cout << " Byte Width " << (int)pair.first << ": " << pair.second.size() << " partitions\n";
    //    int p_id = 0;
    //    for (const auto &p : pair.second) {
    for (size_t width = 0; width < buckets_.size(); ++width) {
        const auto& parts = buckets_[width];
        if (parts.empty()) continue; // Ignorar buckets vacíos (el map no los tenía)
            
        std::cout << " Byte Width " << width << ": " << parts.size() << " partitions\n";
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
    std::cout << "\n";
}

template<typename T>
void SuccinctArray<T>::debug_print_partitions() const {
    //for (const auto &pair : buckets_) {
        //std::cout << " Byte Width " << (int)pair.first << ":\n";
        //int p_id = 0;
        //std::cout << "   Total Partitions: " << pair.second.size() << "\n";
        //std::cout << "Max: " << pair.second.back().max_val << "\n  ";
            
    //}
    for (size_t width = 0; width < buckets_.size(); ++width) {
        const auto& parts = buckets_[width];
        if (parts.empty()) continue; // Ignorar buckets vacíos (el map no los tenía)
            
        std::cout << " Byte Width " << width << ":\n";
        int p_id= 0;
        std::cout << "   Total Partitions: " << parts.size() << "\n";
        std::cout << "Max: " << parts.back().max_val << "\n  ";
    
    }
    std::cout << "\n";
}

template<typename T>
void SuccinctArray<T>::debug_stats() const {
    size_t total_elements = size();
    size_t total_capacity = capacity();
    size_t total_bytes = size_in_bytes();
    size_t exact_bytes = size_in_items();
    //  es 0 si no hay elementos, para evitar división por cero
    if(total_elements == 0) {
        std::cout << "Total Elements: 0\n";
        std::cout << "Total Size with overhead (Bytes): " << total_bytes << "\n";
        std::cout << "Total Size without overhead (Bytes): " << exact_bytes << "\n";
        return;
    }
    double bits_per_element = (exact_bytes * 8.0) / total_elements;
    std::cout << "Total Elements: " << total_elements << "\n";
    std::cout << "Total Capacity: " << total_capacity << "\n";
    std::cout << "Total Size with overhead (Bytes): " << total_bytes << "\n";
    std::cout << "Total Size without overhead (Bytes): " << exact_bytes << "\n";
    std::cout << "Bits per Element: " << bits_per_element << "\n";
    std::cout << "Bytes per Element: " << bits_per_element / 8.0 << "\n";
}
#endif

template<typename T>
void SuccinctArray<T>::update_offsets_from(uint8_t width, size_t part_idx) {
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
    for (uint8_t next_w = width + 1; next_w <= MAX_BYTES; ++next_w) {
        auto &next_parts = buckets_[next_w];

        for (auto &p : next_parts) {
            p.start_index = accumulated;
            accumulated += p.count;
        }
    }
}