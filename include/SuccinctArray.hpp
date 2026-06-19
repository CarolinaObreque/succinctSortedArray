#pragma once

#include <vector>
#include <array>
#include <type_traits>
#include <cstdint>
#include <cmath>
#include "traits.hpp"
#include "Partition.hpp"

template <typename T>
class SuccinctArray{
    //static_assert(std::is_unsigned<T>::value, "T debe ser unsigned.");
    //static_assert(std::is_integral<T>::value,"T debe ser entero.");
    static_assert(is_supported_type_v<T>,"SuccinctArray: tipo no soportado");

    private:
        static constexpr size_t MAX_BYTES = 32;
        //MIEMBROS DE SuccinctArray
        std::array<std::vector<Partition<T>>, MAX_BYTES + 1> buckets_; // Ancho
        void update_offsets_from(uint8_t width, size_t part_idx);
        void erase_from_partition(uint8_t b, size_t p_idx, size_t local_idx);

        //void build_partitions(counts, overhead_factor, mode);
    

    public:

        constexpr static double OVERHEAD_FACTOR = 0.10;

        // CONSTRUCTOR PRINCIPAL
        SuccinctArray()=default;
        //CONSTRUCTOR desde vector: Construye particiones, llena sucio y ordena al final
        SuccinctArray(const std::vector<T> &items, double overhead_factor = OVERHEAD_FACTOR,bool mode = 0);
        
        //Constructor de conversión
        template<typename U>
        SuccinctArray(const SuccinctArray<U>& other);

        //COnstructor de ulong
        using ulong = unsigned long;
        SuccinctArray(ulong* X, ulong n,uint8_t b, double overhead_factor = OVERHEAD_FACTOR,bool mode = 0);

        // Para copiar y mover
        SuccinctArray(const SuccinctArray&) = default;
        SuccinctArray& operator=(const SuccinctArray&) = default;

        SuccinctArray(SuccinctArray&&) noexcept = default;
        SuccinctArray& operator=(SuccinctArray&&) noexcept = default;

        // destructor
        ~SuccinctArray() = default;
        
        // Ordenamiento
        void sort(double overhead_factor);


        //Operaciones
        
        // LOOKUP
        T lookup(size_t index) const;
        // DELETE por pocicion
        void delete_at(size_t index);
        // INSERT OPTIMIZADO O(S)
        void insert(T v);
        // Delete borrar elemento
        void delete_value(T v);
        // Búsqueda binaria optimizada
        std::ptrdiff_t bbsearch(T v) const;


        //funcion para devolver overhead al 0.10 en caso de insert o delete masivos
        void resize_overhead(double overhead= OVERHEAD_FACTOR);

        // INformacion adicional
        size_t size() const;
        size_t capacity() const;
        size_t size_in_bytes() const;
        size_t size_in_items() const;

        const std::array<std::vector<Partition<T>>, MAX_BYTES + 1>& buckets() const { return buckets_; }

        // funciones de debug
        #ifndef NDEBUG
        void debug_print() const;
        void debug_print_partitions() const;
        void debug_stats() const;
        #endif
};

#include "SuccinctArray_impl.hpp"

