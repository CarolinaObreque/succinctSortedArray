#pragma once

#include <cstring>
#include <stdexcept>
#include "Partition.hpp"

template <typename T>
Partition<T>::Partition(size_t cap, uint8_t w) : count(0), capacity(cap), width(w), max_val(0) {
    if (cap > 0 && w > 0) {
        data = new uint8_t[cap * w];
            std::memset(data, 0, cap * w);
        }
    }


template <typename T>
Partition<T>::Partition(const Partition& other) : count(other.count), capacity(other.capacity), width(other.width), start_index(other.start_index), max_val(other.max_val) {
        if (other.data) {
            data = new uint8_t[capacity * width];
            std::memcpy(data, other.data, capacity * width);
        } else {
            data = nullptr;
        }
    }

template <typename T>
Partition<T>& Partition<T>::operator=(const Partition& other) {
    if (this != &other) {
        if (data) delete[] data;
        count = other.count;
        capacity = other.capacity;
        width = other.width;
        start_index = other.start_index;
        max_val = other.max_val;
        if (other.data) {
            data = new uint8_t[capacity * width];
            std::memcpy(data, other.data, capacity * width);
        } else {
            data = nullptr;
        }
    }
    return *this;
}

template <typename T>
Partition<T>::Partition(Partition&& other) noexcept 
        : data(other.data), count(other.count), capacity(other.capacity), 
        width(other.width), start_index(other.start_index), max_val(other.max_val) {
        other.data = nullptr;
        other.count = 0;
        other.capacity = 0;
    }

template <typename T>
Partition<T>& Partition<T>::operator=(Partition&& other) noexcept {
    if (this != &other) {
        if (data) delete[] data;
        data = other.data;
        count = other.count;
        capacity = other.capacity;
        width = other.width;
        start_index = other.start_index;
        max_val = other.max_val;
                
        other.data = nullptr;
        other.count = 0;
        other.capacity = 0;
    }
    return *this;    
}

template <typename T>
T Partition<T>::get(size_t index) const {
    size_t offset = index * width;

    if constexpr (std::is_trivially_copyable_v<T>)
    {
        T val{};
        std::memcpy(&val, data + offset, width);
        return val;
    }
    else
    {
        T val = 0;

        for(size_t j = 0; j < width; ++j)
            val |= (T(data[offset+j]) << (8*j));

        return val;
    }
}
template <typename T>
void Partition<T>::set(size_t index, const T& val) {
    size_t offset = index * width;

    if constexpr (std::is_trivially_copyable_v<T>)
    {
        std::memcpy(data + offset, &val, width);
    }
    else
    {
        T tmp = val;

        for(size_t j = 0; j < width; ++j)
        {
            data[offset+j] =
                static_cast<uint8_t>(tmp & 0xFF);

            tmp >>= 8;
        }
    }
}

template <typename T>
void Partition<T>::resize(size_t new_cap) {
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

template <typename T>
void Partition<T>::insert_at(size_t index, T val) {
    // Desplazar a la derecha desde index
    if (index < count) {
        size_t dest_offset = (index + 1) * width;
        size_t src_offset = index * width;
        size_t bytes_to_move = (count - index) * width;
        std::memmove(data + dest_offset, data + src_offset, bytes_to_move);
    }
    set(index, val);
    count++;
    //actualizamos max_val si es necesario
    if (count > 0 && val > max_val) {
        max_val = val;
    }
}

template <typename T>
void Partition<T>::erase_at(size_t index) {
    if (index < count - 1) {
        size_t dest_offset = index * width;
        size_t src_offset = (index + 1) * width;
        size_t bytes_to_move = (count - 1 - index) * width;
        std::memmove(data + dest_offset, data + src_offset, bytes_to_move);
    }
    count--;
    //actualizamos max_val si es necesario
    if (count > 0) {
        max_val = get(count - 1);
    } else {
        max_val = T{}; // Reiniciar a valor por defecto si la partición queda vacía
    }
}