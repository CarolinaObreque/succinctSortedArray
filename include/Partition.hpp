#pragma once
#include <cstdint>
#include <cstring>

template <typename T>
// STRUCT PARTITION: Gestión manual de memoria cruda
struct Partition {
    uint8_t* data = nullptr; // Puntero al arreglo de bytes
    size_t count = 0;      // Elementos lógicos (usados)
    size_t capacity = 0;   // Capacidad física (slots)
    uint8_t width = 0;       // Ancho en bytes de cada elemento
    size_t start_index = 0; // Índice global del primer elemento (para mapeo lógico)
    T max_val{};    // Router: Valor máximo en esta partición

    // Constructores
    Partition() = default;
    Partition(size_t cap, uint8_t w);

    //Regla de los 5: Destructor
    ~Partition(){
        if (data) {
            delete[] data;
            data = nullptr;
        }
    };
    
    Partition(const Partition& other);
    Partition& operator=(const Partition& other);

    /// Regla de los 5: Constructor de Movimiento (Vital para std::vector<Partition>)
    
    Partition(Partition&& other) noexcept;

    // Regla de los 5: Asignación por Movimiento
    Partition& operator=(Partition&& other) noexcept;

    //--- Operaciones de bajo nivel ---

    // Leer valor
    T get(size_t index) const;
    // Escribir valor
    void set(size_t index, const T& val);
    // Redimensionar con migración de datos
    void resize(size_t new_cap);
    // Insertar desplazando memoria
    void insert_at(size_t index, T val);
    // Borrar desplazando memoria
    void erase_at(size_t index);
    // Verificar si la partición está llena
    bool is_full() const { return count >= capacity; }
    // Obtener el tamaño en bytes ocupado por la partición
    size_t size_bytes() const { return count * width; }
    // Obtener el espacio en bytes total ocupado por la partición incluyendo metadata
    size_t total_bytes() const { return sizeof(*this) + (capacity * width); }


};
#include "Partition_impl.hpp"