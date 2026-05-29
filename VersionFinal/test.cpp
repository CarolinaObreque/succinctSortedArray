#include <iostream>
#include <vector>
#include <cassert>

#include <sdsl/int_vector.hpp>
//#include "succintArray.h"
#include "modificaciones/succintArrayop.hpp"
// Función auxiliar para imprimir colores en la terminal (opcional)
void print_header(const std::string& msg) {
    std::cout << "\n\033[1;34m=== " << msg << " ===\033[0m\n";
}

void print_success(const std::string& msg) {
    std::cout << "\033[1;32m[OK] " << msg << "\033[0m\n";
}
void generar_uniforme(std::vector<uint64_t>& data, int seed) {
    std::mt19937_64 rng(seed);
    
    // m (media del logaritmo) y s (desviación del logaritmo)
    // Ajustados para cubrir desde 1 byte hasta 8 bytes
    // m = 30.0 -> centra la "masa" alrededor de 2^30 (aprox 4 bytes)
    // s = 15.0 -> dispersión muy amplia para llegar a 8 bytes y bajar a 1 byte
    double m = 30.0; 
    double s = 10.0; 
    
    std::lognormal_distribution<double> dist(m, s);
    
    for(size_t i = 0; i < data.size(); ++i) {
        double val = dist(rng);
        
        // Recortar si se pasa del máximo de 64 bits
        if (val > (double)UINT64_MAX) val = (double)UINT64_MAX;
        
        data[i] = static_cast<uint64_t>(val);
    }
}
int main() {
    print_header("Generando datos de prueba");

    // Vamos a crear números que fuercen el uso de diferentes cantidades de bytes
    
    std::vector<uint64_t> data(100);
    
    

    // 8 Bytes (Números muy grandes)
    generar_uniforme(data, 12345);
    // 1 Byte (0 - 255)
    //data.push_back(10);
    //data.push_back(255);
    //data.push_back(0); // Caso borde

    // 2 Bytes (256 - 65535)
    //data.push_back(256);
    //data.push_back(50000);
    //data.push_back(65535);
    //data.push_back(123456789012345ULL);
    // 3 Bytes (65536 - 16777215)
    //data.push_back(65536);
    //data.push_back(1000000);

    std::cout << "Datos generados: " << data.size() << " elementos mixtos.\n";

    // --- TEST 1: Construcción y Lógica de "Paso 1 y 2" ---
    print_header("Test 1: Construcción (Buckets y Compresión)");
    
    SuccintArraysqrt<uint64_t> sa(data);
    // Llamada explícita al nuevo sort con tu lógica

    
    size_t original_size = data.size()*8; // Tamaño en bytes de std::vector<uint64_t>
    size_t compressed_size = sa.size_in_bytes();

    std::cout << "Original Size: " << original_size << " bytes\n";
    std::cout << "Compressed Size: " << compressed_size << " bytes\n";

    if (compressed_size < original_size) {
        std::cout << "¡ÉXITO! La estructura ocupa menos espacio.\n";
    }

    // Mostramos la estructura interna para verificar visualmente la lógica de bytes
    std::cout << "Estructura interna (debe mostrar anchos de bits variables):\n";
    sa.debug_print();
    // --- TEST 2: Integridad de los datos (Búsqueda) ---
    print_header("Test 2: Verificación de valores (bbsearch)");
    
    bool all_found = true;
    for (uint64_t val : data) {
        if (sa.bbsearch(val) == -1) {
            std::cerr << "[ERROR] Valor perdido: " << val << "\n";
            all_found = false;
        }
    }

    if (all_found) {
        print_success("Todos los valores insertados fueron encontrados correctamente.");
    }

    // Probar un valor que NO existe
    if (sa.bbsearch(99999999) == -1) {
        print_success("Búsqueda de valor inexistente retornó -1 correctamente.");
    } else {
        std::cerr << "[ERROR] Se encontró un valor que no debería existir.\n";
    }

    // --- TEST 3: Operaciones Dinámicas (Insert/Erase) ---
    print_header("Test 3: Insertar y Borrar");

    uint64_t new_val = 300; // Requiere 2 bytes
    std::cout << "Insertando valor: " << new_val << "...\n";
    sa.insert(new_val);

    if (sa.bbsearch(new_val) != -1) {
        print_success("Valor insertado encontrado.");
    }
    sa.debug_print();

    uint64_t v = sa.lookup(sa.bbsearch(new_val));
    std::cout << "Lookup del valor insertado: " << v << "\n";
    
    std::cout << "Borrando valor: " << new_val << "...\n";
    sa.erase(new_val);

    if (sa.bbsearch(new_val) == -1) {
        print_success("Valor borrado correctamente (ya no se encuentra).");
    }
    sa.debug_print();
    sa.erase(0);

    // --- TEST 4: Verificación de Lookup por índice global ---
    // Nota: SimpleBuckets reordena los elementos por tamaño de bucket.
    // Los de 1 byte van primero, luego 2 bytes, etc.
    print_header("Test 4: Lookup (Acceso por índice)");
    
    try {
        // Sabemos que tenemos tres números de 1 byte: 10, 255, 0.
        // Dependiendo del orden de inserción en el mapa auxiliar del constructor,
        // los índices 0, 1 y 2 deberían ser números menores a 256.
        uint64_t v0 = sa.lookup(0);
        uint64_t v1 = sa.lookup(1);
        uint64_t v2 = sa.lookup(2);

        std::cout << "Primeros 3 elementos (Bucket 1 byte): " << v0 << ", " << v1 << ", " << v2 << "\n";
        
        /*if (v0 <= 255 && v1 <= 255 && v2 <= 255) {
            print_success("Los primeros índices corresponden al Bucket de 1 byte.");
        } else {
            std::cerr << "[ERROR] Los índices no parecen estar ordenados por buckets.\n";
        }*/
       
    } catch (const std::exception& e) {
        std::cerr << "[ERROR] Excepción en lookup: " << e.what() << "\n";
    }

    print_header("Resumen Final");
    std::cout << "Tests finalizados.\n";

    return 0;
}
