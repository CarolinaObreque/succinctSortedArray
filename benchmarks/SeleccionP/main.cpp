#include <iostream>
#include <fstream>
#include <vector>
#include <chrono>
#include <algorithm>
#include <random>

// Ajusta estos includes a tus headers reales
#include "../../include/SuccinctArray.hpp"

// ==========================================
// CONFIGURACIÓN DEL EXPERIMENTO K
// ==========================================
static const std::vector<size_t> N_VALUES     = {100'000, 1'000'000, 10'000'000}; // Tamaños de entrada
static const std::string         DIST         = "worstcase"; // fija una distribución
static const int                 REPETITIONS  = 7;
static const int                 WARMUP       = 1;
static const size_t              N_QUERIES    = 10'000;

// Estrategias a comparar
struct KConfig {
    std::string   name;
    double        factor;
    PartitionStrategy strategy;
};

static const std::vector<KConfig> K_CONFIGS = {
    {"P32", 32.0,   PartitionStrategy::LINEAR},
    {"P64", 64.0,   PartitionStrategy::LINEAR},
    {"P128",128.0,  PartitionStrategy::LINEAR},
    {"P256",256.0,  PartitionStrategy::LINEAR},
    {"LOG2",      1.0, PartitionStrategy::LOG2},     // p = log2(n)
    {"LOG10",     1.0, PartitionStrategy::LOG10},    // p = log10(n)
    {"SQRT",      1.0, PartitionStrategy::SQRT},     // p = √n
    {"CBRT",      1.0, PartitionStrategy::CBRT},     // p = ∛n
    {"N_LOG2",    1.0, PartitionStrategy::N_OVER_LOG2},   // p = n/log2(n)
    {"N_LOG10",   1.0, PartitionStrategy::N_OVER_LOG10},  // p = n/log10(n)
    {"HALF_N",    2.0, PartitionStrategy::N_OVER_K},      // p = n/2
    {"QUARTER_N", 4.0, PartitionStrategy::N_OVER_K},      // p = n/4
    {"EIGHTH_N",  8.0, PartitionStrategy::N_OVER_K},      // p = n/8
};

// ==========================================
// GENERADORES DE DATOS
// ==========================================
std::vector<uint64_t> generate_worst_case(size_t n) {
    // Todos los valores entre 2^56 y 2^64-1
    // Así todos requieren 8 bytes → mismo bucket → máximo desplazamiento
    std::mt19937_64 rng(42);
    std::uniform_int_distribution<uint64_t> dist(
        (uint64_t)1 << 56,           // 2^56: mínimo valor de 8 bytes
        std::numeric_limits<uint64_t>::max()
    );
    std::vector<uint64_t> data(n);
    for (auto& x : data) x = dist(rng);
    return data;
}

// ==========================================
// MEDICIÓN
// ==========================================
template<typename Fn>
double measure_median_ns(Fn&& fn, size_t count) {
    std::vector<double> times;
    times.reserve(REPETITIONS + WARMUP);
    for (int i = 0; i < REPETITIONS + WARMUP; ++i) {
        auto t0 = std::chrono::high_resolution_clock::now();
        fn();
        auto t1 = std::chrono::high_resolution_clock::now();
        if (i >= WARMUP)
            times.push_back(
                std::chrono::duration<double, std::nano>(t1 - t0).count() / count
            );
    }
    std::nth_element(times.begin(), times.begin() + times.size()/2, times.end());
    return times[times.size()/2]; 
}

// ==========================================
// EXPERIMENTO PRINCIPAL
// ==========================================
int main() {
    std::ofstream csv("results/exp_k.csv");
    csv << "config,n,operation,value\n";

    for (size_t N : N_VALUES) {
        auto start_total = std::chrono::steady_clock::now();
        std::cout << "N = " << N << "\n";
        
        // Generar datos una sola vez por N
        auto dataset = generate_worst_case(N);

        // Queries: mezcla de hits y misses
        std::mt19937_64 rng(123);
        std::vector<uint64_t> queries;
        queries.reserve(N_QUERIES);
        // 50% hits
        std::sample(dataset.begin(), dataset.end(),
                    std::back_inserter(queries), N_QUERIES/2, rng);
        // 50% misses (valores que probablemente no están)
        // Reemplaza la generación de queries en main():
        std::uniform_int_distribution<uint64_t> dist_insert(
            (uint64_t)1 << 56,
            std::numeric_limits<uint64_t>::max()
        );
        for (size_t i = 0; i < N_QUERIES; ++i)
            queries.push_back(dist_insert(rng));
        std::shuffle(queries.begin(), queries.end(), rng);

        for (const auto& cfg : K_CONFIGS) {
            std::cout << "  config = " << cfg.name << "\n";
            // --- BUILD ---
            SuccinctArray<uint64_t>* arr = nullptr;
            double build_ns = measure_median_ns([&](){
                delete arr;
                arr = new SuccinctArray<uint64_t>(dataset,0, cfg.factor, cfg.strategy);
            }, N);
            csv << cfg.name << "," << N << ",BUILD," << build_ns << "\n";

            if (!arr) continue;
            // --- MEMORIA ---
            size_t mem = arr->size_in_bytes();
            csv << cfg.name << "," << N << ",MEMORY," << mem << "\n";
            size_t mem_elem = arr->size_in_items();
            csv << cfg.name << "," << N << ",MEMORY_ELEM," << mem_elem << "\n";

            // --- INSERT ---
            // Reconstruye para tener estado limpio antes de insertar
            delete arr;
            arr = new SuccinctArray<uint64_t>(dataset,0, cfg.factor, cfg.strategy);
            double insert_ns = measure_median_ns([&](){
                // Mide una sola inserción promediada sobre N_QUERIES
                for (auto x : queries) arr->insert(x);
            }, N_QUERIES);
            csv << cfg.name << "," << N << ",INSERT," << insert_ns << "\n";

            // --- SEARCH ---
            double search_ns = measure_median_ns([&](){
                volatile long long t = 0;
                for (auto x : queries) t += arr->bbsearch(x);
            }, N_QUERIES);
            csv << cfg.name << "," << N << ",SEARCH," << search_ns << "\n";

            // --- DELETE ---
            double delete_ns = measure_median_ns([&](){
                for (auto x : queries) arr->delete_value(x);
            }, N_QUERIES);
            csv << cfg.name << "," << N << ",DELETE," << delete_ns << "\n";

            delete arr;
            std::cout << "    [OK]\n";
        }
        std::cerr << "N = " << N << " ["
          << std::chrono::duration<double>(
                 std::chrono::steady_clock::now() - start_total
             ).count() << "s transcurridos]\n";
    }

    csv.close();
    std::cout << "Listo: exp_k.csv\n";
    return 0;
}