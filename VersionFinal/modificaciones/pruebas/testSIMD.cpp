#include <iostream>
#include <vector>
#include <algorithm>
#include <chrono>
#include <random>
#include <iomanip>
#include <string>

// ==========================================
// TUS INCLUDES
// ==========================================
// Asegúrate de que la clase en este archivo se llame "SuccintArray"
#include "../SuccintArraySimple.h" 

// Asegúrate de que la clase en este archivo se llame "SuccintArraySIMD"
#include "../SuccintArraySIMD.h"

using namespace std::chrono;

// Configuración
const size_t N_ELEMENTS = 1'000'000; // 1 Millón
const size_t N_OPS = 100'000;        // 10% para operaciones dinámicas

// Estructura para guardar resultados
struct Result {
    double t_build;
    double t_insert;
    double t_search;
    double t_lookup;
    double t_delete;
    size_t memory;
};

// Función genérica de prueba
template <typename Structure>
Result run_benchmark(const std::vector<uint64_t>& base_data, 
                     const std::vector<uint64_t>& ops_data,
                     const std::vector<size_t>& lookup_indices) {
    Result res;
    Structure* s = nullptr;

    // 1. BUILD
    auto start = high_resolution_clock::now();
    s = new Structure(base_data);
    auto end = high_resolution_clock::now();
    res.t_build = duration_cast<microseconds>(end - start).count() / 1000000.0;
    
    res.memory = s->size_in_bytes();

    // 2. INSERT (Insertar nuevos elementos)
    start = high_resolution_clock::now();
    for(auto x : ops_data) s->insert(x);
    end = high_resolution_clock::now();
    res.t_insert = duration_cast<microseconds>(end - start).count() / 1000000.0;

    // 3. BBSEARCH (Buscar los elementos recién insertados - Hit asegurado)
    start = high_resolution_clock::now();
    volatile long long dummy = 0;
    for(auto x : ops_data) dummy += s->bbsearch(x);
    end = high_resolution_clock::now();
    res.t_search = duration_cast<microseconds>(end - start).count() / 1000000.0;

    // 4. LOOKUP (Acceso aleatorio por índice)
    start = high_resolution_clock::now();
    for(auto idx : lookup_indices) {
        // Aseguramos que el índice sea válido tras las inserciones
        if (idx < s->size()) dummy += s->lookup(idx);
    }
    end = high_resolution_clock::now();
    res.t_lookup = duration_cast<microseconds>(end - start).count() / 1000000.0;

    // 5. DELETE (Borrar los elementos insertados)
    start = high_resolution_clock::now();
    for(auto x : ops_data) s->erase(x);
    end = high_resolution_clock::now();
    res.t_delete = duration_cast<microseconds>(end - start).count() / 1000000.0;

    delete s;
    return res;
}

void print_row(std::string op, double t_orig, double t_simd) {
    double speedup = t_orig / t_simd;
    std::cout << std::left << std::setw(15) << op 
              << std::fixed << std::setprecision(4) 
              << std::setw(15) << t_orig 
              << std::setw(15) << t_simd 
              << "\033[1;32m" << speedup << "x\033[0m" << "\n";
}

int main() {
    std::cout << "Generando dataset (" << N_ELEMENTS << " elementos)...\n";
    std::mt19937_64 rng(42);
    std::uniform_int_distribution<uint64_t> dist(0, std::numeric_limits<uint64_t>::max());

    std::vector<uint64_t> base_data(N_ELEMENTS);
    std::vector<uint64_t> ops_data(N_OPS);
    std::vector<size_t> lookup_indices(N_OPS);

    for(auto& x : base_data) x = dist(rng);
    for(auto& x : ops_data) x = dist(rng);
    
    // Generar índices para lookup
    std::uniform_int_distribution<size_t> dist_idx(0, N_ELEMENTS - 1);
    for(auto& x : lookup_indices) x = dist_idx(rng);

    std::cout << "=== INICIANDO BENCHMARK COMPARATIVO ===\n";
    std::cout << "Original: SuccintArray.h\n";
    std::cout << "SIMD    : SuccintArraySIMD.h (AVX2)\n";
    std::cout << "------------------------------------------------------------\n";
    std::cout << std::left << std::setw(15) << "OPERATION" 
              << std::setw(15) << "ORIGINAL (s)" 
              << std::setw(15) << "SIMD (s)" 
              << "SPEEDUP" << "\n";
    std::cout << "------------------------------------------------------------\n";

    // 1. Correr Original
    Result r_orig = run_benchmark<SuccintArraySimple<uint64_t>>(base_data, ops_data, lookup_indices);

    // 2. Correr SIMD
    Result r_simd = run_benchmark<SuccintArraySIMD<uint64_t>>(base_data, ops_data, lookup_indices);

    // 3. Mostrar Resultados
    print_row("BUILD", r_orig.t_build, r_simd.t_build);
    print_row("INSERT", r_orig.t_insert, r_simd.t_insert);
    print_row("BBSEARCH", r_orig.t_search, r_simd.t_search);
    print_row("LOOKUP", r_orig.t_lookup, r_simd.t_lookup);
    print_row("DELETE", r_orig.t_delete, r_simd.t_delete);

    std::cout << "------------------------------------------------------------\n";
    std::cout << "RAM Usage (Orig): " << (r_orig.memory / 1024.0 / 1024.0) << " MB\n";
    std::cout << "RAM Usage (SIMD): " << (r_simd.memory / 1024.0 / 1024.0) << " MB\n";
    std::cout << "Overhead SIMD   : " << std::fixed << std::setprecision(2) 
              << (double)r_simd.memory / r_orig.memory * 100.0 - 100.0 << "%\n";
    
    return 0;
}