#include <iostream>
#include <vector>
#include <algorithm>
#include <random>
#include <cstring>
#include <iomanip>

//#include "SuccintArray.h"
//#include "modificaciones/succintArrayop.hpp"
#include "../include/SuccinctArray.hpp"

// ==========================================
// 1. DEFINICIÓN DE UN TIPO DE 32 BYTES (256 Bits)
// ==========================================
struct UInt256 {
    uint8_t data[32]; // 32 bytes de datos crudos

    // Constructores
    UInt256() { std::memset(data, 0, 32); }
    
    // Constructor desde uint64 para facilitar pruebas pequeñas
    UInt256(uint64_t v) {
        std::memset(data, 0, 32);
        std::memcpy(data, &v, sizeof(uint64_t)); // Little Endian
    }

    // OPERADORES DE COMPARACIÓN (Necesarios para sort y bbsearch)
    // Comparamos byte a byte desde el más significativo (Little Endian: índice 31 es MSB)
    bool operator<(const UInt256& other) const {
        for (int i = 31; i >= 0; --i) {
            if (data[i] < other.data[i]) return true;
            if (data[i] > other.data[i]) return false;
        }
        return false;
    }
    
    bool operator>(const UInt256& other) const { return other < *this; }
    bool operator<=(const UInt256& other) const { return !(*this > other); }
    bool operator>=(const UInt256& other) const { return !(*this < other); }
    bool operator==(const UInt256& other) const {
        return std::memcmp(data, other.data, 32) == 0;
    }
    bool operator!=(const UInt256& other) const { return !(*this == other); }
};

// Sobrecarga para imprimir
std::ostream& operator<<(std::ostream& os, const UInt256& val) {
    os << "0x";
    for (int i = 31; i >= 0; --i) {
        os << std::hex << std::setw(2) << std::setfill('0') << (int)val.data[i];
    }
    os << std::dec;
    return os;
}

// ==========================================
// 2. ESPECIALIZACIÓN DE "BYTES NEEDED"
// ==========================================
// Necesitamos decirle a SuccintArray cuántos bytes ocupa realmente el número.
// Como no podemos modificar la clase fácilmente con templates parciales sin cambiar su diseño,
// asumiremos que modificaste SuccintArray para llamar a una función global o estática.

// IMPORTANTE: Copia esta lógica dentro de tu clase SuccintArray o hazla visible
/*
   static uint8_t bytes_needed_for_value(const UInt256& v) {
       // Buscar el byte más significativo que no sea cero
       for (int i = 31; i >= 0; --i) {
           if (v.data[i] != 0) return i + 1;
       }
       return 1; // Si es 0, ocupa 1 byte
   }
*/

// Para simularlo en el test, usaremos un Wrapper o inyectaremos la especialización 
// si SuccintArray usa una función externa. 
// **Asumiendo que has reemplazado la función estática interna de SuccintArray con esta lógica:**
/*
template<>
uint8_t SuccintArray<UInt256>::bytes_needed_for_value(uint64_t v_falsa) {
    return 0; // Dummy para que compile si quedo la anterior
}

// Especialización total del método privado (si es posible) o simplemente
// cambia el método dentro de SuccintArray para que use sobrecarga:
/*
    static uint8_t bytes_needed(uint64_t v) { ... lógica u64 ... }
    static uint8_t bytes_needed(const UInt256& v) { ... lógica u256 ... }
*/

// ==========================================
// 3. GENERADOR DE DATOS DE 32 BYTES
// ==========================================
void generar_datos_u256(std::vector<UInt256>& dataset, size_t count) {
    std::mt19937 rng(12345);
    std::uniform_int_distribution<uint16_t> byte_dist(0, 255);
    std::uniform_int_distribution<int> width_dist(1, 32); // Randomizar cuántos bytes se usan

    for (size_t i = 0; i < count; ++i) {
        UInt256 val;
        int active_bytes = width_dist(rng); // Decidir "tamaño" del número (1..32 bytes)
        
        for (int b = 0; b < active_bytes; ++b) {
            val.data[b] = (uint8_t)byte_dist(rng);
        }
        // Asegurar que el byte más significativo no sea 0 para respetar el "active_bytes"
        if (val.data[active_bytes-1] == 0) val.data[active_bytes-1] = 1;
        
        dataset.push_back(val);
    }
}

// ==========================================
// 4. MAIN TEST
// ==========================================
int main() {
    std::cout << "\n=== TEST SUCCINTARRAY CON 32 BYTES (256 BITS) ===\n";

    // 1. Generar Datos
    std::vector<UInt256> data;
    size_t N = 1000000;
    generar_datos_u256(data, N);
    
    // Agregar casos extremos manualmente
    UInt256 max_val; std::memset(max_val.data, 0xFF, 32); // Todos unos (Max posible)
    UInt256 min_val; std::memset(min_val.data, 0, 32);    // Cero
    data.push_back(max_val);
    data.push_back(min_val);
    
    std::cout << "Datos generados: " << data.size() << " elementos mixtos (1 a 32 bytes).\n";

    // 2. Construcción
    std::cout << "Construyendo SuccintArray...\n";
    SuccinctArray<UInt256> sa(data,0.1);
    size_t raw_size = data.size() * 32; // 32 bytes por elemento original
    size_t compressed_size = sa.size_in_bytes();
    size_t item_size = sa.size_in_items();
    size_t tamano = sa.size();
    size_t capacity = sa.capacity();

    std::cout << "Número de elementos en SuccintArray: " << tamano << "\n";
    std::cout << "Original Size: " << raw_size << " bytes\n";
    std::cout << "Succint  Size: " << compressed_size << " bytes\n";
    std::cout << "Ratio: " << (double)compressed_size / raw_size * 100.0 << "%\n";

    std::cout << "Tamaño en items (bytes efectivos): " << item_size << " bytes\n";
    std::cout << "Capacidad total (bytes disponibles): " << capacity << " bytes\n";

    //sa.debug_print(); // Deberías ver buckets hasta "Byte Width 32"

    // 3. Verificación (bbsearch)
    //std::cout << "\nVerificando integridad de datos...\n";
    bool ok = true;
    for (const auto& v : data) {
        if (sa.bbsearch(v) == -1) {
            std::cout << "[ERROR] No se encontró: " << v << "\n";
            ok = false;
            break;
        }
        else{
            //std::cout << "encontrado en posicion " << sa.bbsearch(v) << ":  " << v << "\n";
        }
    }
    if (ok) std::cout << "[OK] Todos los elementos encontrados.\n";
 
    // 4. Insertar y Borrar elemento gigante
    std::cout << "\nTest Dinámico (Insert/Erase)...\n";
    UInt256 mid_val; 
    std::memset(mid_val.data, 0xAA, 16); // Un valor de 16 bytes

    sa.insert(mid_val);
    if (sa.bbsearch(mid_val) != -1) {//std::cout << "[OK] Insertado valor de 16 bytes.\n";
    std::cout << "valor insertado en posicion " << sa.bbsearch(mid_val) << ":  " << mid_val << "\n";}
    else std::cout << "[FAIL] Falló inserción.\n";

    sa.delete_value(mid_val);
    if (sa.bbsearch(mid_val) == -1) std::cout << "[OK] Borrado valor de 16 bytes.\n";
    else std::cout << "[FAIL] Falló borrado.\n";

    return 0;
}
