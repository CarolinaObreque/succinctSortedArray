#include <iostream>
#include <vector>
#include <algorithm>
#include <chrono>
#include <random>
#include <set>
#include <iomanip>

// Asegúrate de que este archivo existe y tiene la última versión de tu código
#include "../succintArray.h" 
#include "succintArraySimple.hpp"

// ==========================================
// UTILIDADES DE TIEMPO Y VISUALIZACIÓN
// ==========================================
using namespace std::chrono;

// Colores para la terminal
const std::string RESET = "\033[0m";
const std::string RED = "\033[1;31m";
const std::string GREEN = "\033[1;32m";
const std::string YELLOW = "\033[1;33m";
const std::string CYAN = "\033[1;36m";

// Función para medir tiempo de ejecución de una lambda
template<typename Func>
long long measure_time(Func f) {
    auto start = high_resolution_clock::now();
    f();
    auto stop = high_resolution_clock::now();
    return duration_cast<microseconds>(stop - start).count();
}

void print_result(std::string name, long long t_vec, long long t_succ,long long t_succ1) {
    std::cout << std::left << std::setw(30) << name 
              << "| Vector: " << std::setw(10) << (std::to_string(t_vec) + "us")
              << "| Succint: " << std::setw(10) << (std::to_string(t_succ) + "us")
                << "| Succint1: " << std::setw(10) << (std::to_string(t_succ1) + "us");

    if (t_succ < t_vec) {
        double speedup = (double)t_vec / (double)t_succ;
        std::cout << GREEN << " -> SuccintArray GANA (x" << std::setprecision(2) << speedup << " más rápido)" << RESET << "\n";
    } else {
        double slowdown = (double)t_succ / (double)t_vec;
        std::cout << RED << " -> Vector GANA (x" << std::setprecision(2) << slowdown << " más rápido)" << RESET << "\n";
    }
}

// ==========================================
// FUNCIONES DE APOYO PARA STD::VECTOR
// (Para simular el comportamiento ordenado)
// ==========================================

// Inserción manteniendo orden: O(N)
void vector_sorted_insert(std::vector<uint64_t>& v, uint64_t val) {
    auto it = std::lower_bound(v.begin(), v.end(), val);
    v.insert(it, val);
}

// Búsqueda binaria: O(log N) - Retorna índice o -1
long long vector_sorted_bbsearch(const std::vector<uint64_t>& v, uint64_t val) {
    auto it = std::lower_bound(v.begin(), v.end(), val);
    if (it != v.end() && *it == val) {
        return std::distance(v.begin(), it);
    }
    return -1;
}

// Borrado manteniendo orden: O(N)
void vector_sorted_erase(std::vector<uint64_t>& v, uint64_t val) {
    auto it = std::lower_bound(v.begin(), v.end(), val);
    if (it != v.end() && *it == val) {
        v.erase(it);
    }
}

// ==========================================
// MAIN BENCHMARK
// ==========================================
int main() {
    std::cout << CYAN << "=== INICIANDO BENCHMARK: SuccintArray vs std::vector ===\n" << RESET;

    // 1. CONFIGURACIÓN DE DATOS
    const size_t INITIAL_SIZE = 100000000; // 1 millón de elementos iniciales
    const size_t OPS_COUNT = 1000;      // 1000 operaciones para medir (Insert/bbsearch/Delete)
    
    std::mt19937_64 rng(42);
    std::uniform_int_distribution<uint64_t> dist_large(0, 1000000000000ULL); // Rango de 8 bytes aprox

    std::vector<uint64_t> dataset;
    std::vector<uint64_t> values_to_insert;
    std::vector<uint64_t> values_not_existing;
    
    // Generar dataset inicial
    std::cout << "Generando " << INITIAL_SIZE << " elementos...\n";
    for(size_t i=0; i<INITIAL_SIZE; ++i) dataset.push_back(dist_large(rng));

    // Generar valores para insertar luego
    for(size_t i=0; i<OPS_COUNT; ++i) values_to_insert.push_back(dist_large(rng));

    // Generar valores que NO existen (para worst case bbsearch/delete)
    // Usamos un número impar muy grande o algo fuera de rango si fuera posible, 
    // aquí probamos suerte y verificamos.
    while(values_not_existing.size() < OPS_COUNT) {
        uint64_t v = dist_large(rng);
        // Búsqueda lineal simple para asegurar que no está en el dataset original
        bool exists = false;
        for(auto x : dataset) if(x == v) { exists = true; break; }
        if(!exists) values_not_existing.push_back(v);
    }

    // Copias independientes para cada estructura
    std::vector<uint64_t> vec_data = dataset;
    std::vector<uint64_t> succ_input = dataset; // Copia para construir el Succint

    // ==========================================
    // TEST 1: CONSTRUCCIÓN (Load + Sort)
    // ==========================================
    std::cout << YELLOW << "\n[TEST 1] Construcción (Batch Load + Ordenamiento)...\n" << RESET;
    
    // Vector: Push back + std::sort
    long long t_vec_build = measure_time([&](){
        std::sort(vec_data.begin(), vec_data.end());
    });

    // Succint: Constructor (que hace sort interno)
    SuccintArray<uint64_t>* sa = nullptr;
    long long t_succ_build = measure_time([&](){
        sa = new SuccintArray<uint64_t>(succ_input);
    });

    SuccintArraySimple<uint64_t>* sa1 = nullptr;
    long long t_succ1_build = measure_time([&](){
        sa1 = new SuccintArraySimple<uint64_t>(succ_input);
    });

    print_result("Build Time", t_vec_build, t_succ_build, t_succ1_build);


    // ==========================================
    // TEST 2: INSERT (Elemento Nuevo)
    // ==========================================
    std::cout << YELLOW << "\n[TEST 2] Inserción (" << OPS_COUNT << " elementos nuevos)...\n" << RESET;

    long long t_vec_ins = measure_time([&](){
        for(auto v : values_to_insert) vector_sorted_insert(vec_data, v);
    });

    long long t_succ_ins = measure_time([&](){
        for(auto v : values_to_insert) sa->insert(v);
    });

    long long t_succ1_ins = measure_time([&](){
        for(auto v : values_to_insert) sa1->insert(v);
    }); 

    print_result("Insert Random", t_vec_ins, t_succ_ins, t_succ1_ins);


    // ==========================================
    // TEST 3: LOOKUP / bbsearch (Existente)
    // ==========================================
    std::cout << YELLOW << "\n[TEST 3] Búsqueda (Valores que SÍ existen)...\n" << RESET;
    
    // Usamos una muestra de los insertados para asegurar que existen
    std::vector<uint64_t> bbsearch_queries = values_to_insert; 

    long long t_vec_bbsearch = measure_time([&](){
        volatile long long dummy = 0; // Evitar optimización
        for(auto v : bbsearch_queries) dummy += vector_sorted_bbsearch(vec_data, v);
    });

    long long t_succ_bbsearch = measure_time([&](){
        volatile long long dummy = 0;
        for(auto v : bbsearch_queries) dummy += sa->bbsearch(v);
    });

    long long t_succ1_bbsearch = measure_time([&](){
        volatile long long dummy = 0;
        for(auto v : bbsearch_queries) dummy += sa1->bbsearch(v);
    }); 
    print_result("bbsearch (Found)", t_vec_bbsearch, t_succ_bbsearch, t_succ1_bbsearch);


    // ==========================================
    // TEST 4: LOOKUP / bbsearch (No Existente)
    // ==========================================
    std::cout << YELLOW << "\n[TEST 4] Búsqueda (Valores que NO existen)...\n" << RESET;

    long long t_vec_miss = measure_time([&](){
        volatile long long dummy = 0;
        for(auto v : values_not_existing) dummy += vector_sorted_bbsearch(vec_data, v);
    });

    long long t_succ_miss = measure_time([&](){
        volatile long long dummy = 0;
        for(auto v : values_not_existing) dummy += sa->bbsearch(v);
    });

    long long t_succ1_miss = measure_time([&](){
        volatile long long dummy = 0;
        for(auto v : values_not_existing) dummy += sa1->bbsearch(v);
    }); 

    print_result("bbsearch (Miss)", t_vec_miss, t_succ_miss, t_succ1_miss);


    // ==========================================
    // TEST 5: DELETE / ERASE (Existente)
    // ==========================================
    std::cout << YELLOW << "\n[TEST 5] Eliminar (Valores que SÍ existen)...\n" << RESET;

    // Borramos los que insertamos en el Test 2
    long long t_vec_del = measure_time([&](){
        for(auto v : values_to_insert) vector_sorted_erase(vec_data, v);
    });

    long long t_succ_del = measure_time([&](){
        for(auto v : values_to_insert) sa->erase(v);
    });

    long long t_succ1_del = measure_time([&](){
        for(auto v : values_to_insert) sa1->erase(v);
    });
    print_result("Erase (Found)", t_vec_del, t_succ_del, t_succ1_del);


    // ==========================================
    // TEST 6: DELETE / ERASE (No Existente)
    // ==========================================
    std::cout << YELLOW << "\n[TEST 6] Eliminar (Valores que NO existen)...\n" << RESET;

    long long t_vec_del_miss = measure_time([&](){
        for(auto v : values_not_existing) vector_sorted_erase(vec_data, v);
    });

    long long t_succ_del_miss = measure_time([&](){
        for(auto v : values_not_existing) sa->erase(v);
    });
    long long t_succ1_del_miss = measure_time([&](){
        for(auto v : values_not_existing) sa1->erase(v);
    });

    print_result("Erase (Miss)", t_vec_del_miss, t_succ_del_miss, t_succ1_del_miss);

    // ==========================================
    // REPORTE DE MEMORIA (Estimado)
    // ==========================================
    std::cout << YELLOW << "\n[INFO] Consumo de Memoria Final\n" << RESET;
    size_t vec_mem = vec_data.capacity() * sizeof(uint64_t);
    size_t succ_mem = sa->size_in_bytes();
    size_t succ1_mem = sa1->size_in_bytes();
    
    std::cout << "Vector:      " << vec_mem << " bytes\n";
    std::cout << "SuccintArray: " << succ_mem << " bytes\n";
    std::cout << "SuccintArray1: " << succ1_mem << " bytes\n";
    std::cout << "Ratio: " << (double)succ_mem / vec_mem * 100.0 << "%\n";
    std::cout << "Ratio1: " << (double)succ1_mem / vec_mem * 100.0 << "%\n";

    delete sa;
    delete sa1;
    return 0;
}
