#include <iostream>
#include <vector>
#include <algorithm>
#include <chrono>
#include <random>
#include <iomanip>
#include <fstream>
#include <limits>
#include <cmath>
#include <unistd.h> // Para sysconf

// ==========================================
// TUS 3 INCLUDES
// ==========================================
#include "../../succintArray.h"        // Versión 1: LOG Partition (Original)
#include "../succintArraySimple.h"     // Versión 2: Simple Buckets (Solo 1 bucket por ancho)
#include "../SuccintArrayop.h"              // Versión 3: SuccintArraysqrt (SQRT o Tu versión optimizada)

using namespace std::chrono;

// ==========================================
// CONFIGURACIÓN Y UTILIDADES
// ==========================================
bool stop_benchmark = false;

template<typename Func>
void run_test(std::ofstream& csv, std::string st_name, int p, size_t n, std::string op, Func f, size_t mem_bytes = 0) {
    if (stop_benchmark) return;

    //std::cout << "   -> " << st_name << " [" << op << "]... " << std::flush;

    try {
        auto start = high_resolution_clock::now();
        f();
        auto stop = high_resolution_clock::now();
        
        long long duration = duration_cast<microseconds>(stop - start).count();
        double seconds = duration / 1000000.0;

       // std::cout << "Done (" << seconds << " s) ";
        //if (mem_bytes > 0) {
         //   std::cout << "| RAM: " << (mem_bytes / 1024 / 1024) << " MB";
        //}
        //std::cout << "\n";
        
        // CSV: Estructura,Potencia_P,N_Elementos,Operacion,Tiempo_Segundos,Memoria_Bytes
        csv << st_name << "," << p << "," << n << "," << op << "," << seconds << "," << mem_bytes << "\n";
        csv.flush(); 

    } catch (const std::bad_alloc& e) {
        //std::cout << "FAIL (Out of Memory)\n";
        csv << st_name << "," << p << "," << n << "," << op << ",-1,-1\n";
        csv.flush();
        stop_benchmark = true; 
    } catch (...) {
        //std::cout << "FAIL (Error)\n";
        csv << st_name << "," << p << "," << n << "," << op << ",-2,-2\n";
        csv.flush();
    }
}

// Helpers Vector STD
void vec_insert(std::vector<uint64_t>& v, uint64_t val) {
    auto it = std::lower_bound(v.begin(), v.end(), val);
    v.insert(it, val);
}
long long vec_search(const std::vector<uint64_t>& v, uint64_t val) {
    auto it = std::lower_bound(v.begin(), v.end(), val);
    if (it != v.end() && *it == val) return std::distance(v.begin(), it);
    return -1;
}
void vec_erase(std::vector<uint64_t>& v, uint64_t val) {
    auto it = std::lower_bound(v.begin(), v.end(), val);
    if (it != v.end() && *it == val) v.erase(it);
}

// ==========================================
// MAIN
// ==========================================
int main() {
    // Archivo CSV
    std::ofstream csv_file("benchmark_final_3versions.csv");
    csv_file << "Estructura,Potencia_P,N_Elementos,Operacion,Tiempo_Segundos,Memoria_Bytes\n";

    std::cout << "=== BENCHMARK FINAL (3 VERSIONES) ===\n";
    std::cout << "Hardware: Threadripper Pro (128GB RAM)\n";
    std::cout << "Rango: 2^10 hasta 2^32\n";
    std::cout << "Salida: benchmark_final_3versions.csv\n\n";

    const size_t OPS_COUNT = 1000; 
    std::mt19937_64 rng(42);
    std::uniform_int_distribution<uint64_t> dist(0, std::numeric_limits<uint64_t>::max());

    // Iteramos potencias de 2
    for (int p = 10; p <= 32; ++p) {
        if (stop_benchmark) break;

        size_t N = 1ULL << p; // 2^p
        double size_gb = (double)N * 8.0 / (1024.0*1024.0*1024.0);

        std::cout << "\n========================================\n";
        std::cout << " P = " << p << " (N = " << N << ") | Data RAW: " << std::fixed << std::setprecision(2) << size_gb << " GB\n";
        std::cout << "========================================\n";

        // 1. GENERAR DATASET BASE (Solo lectura)
        std::vector<uint64_t> dataset;
        std::vector<uint64_t> queries_hit;
        std::vector<uint64_t> queries_miss; // Podrías usarlo si quieres medir Search Miss

        try {
            std::cout << "Generando Dataset... " << std::flush;
            dataset.reserve(N);
            for(size_t i=0; i<N; ++i) dataset.push_back(dist(rng));
            
            for(size_t i=0; i<OPS_COUNT; ++i) queries_hit.push_back(dist(rng));
            // for(size_t i=0; i<OPS_COUNT; ++i) queries_miss.push_back(dist(rng));
            std::cout << "OK.\n";
        } catch (const std::bad_alloc& e) {
            std::cout << "CRITICAL: Fallo al crear Dataset base. Fin.\n";
            break;
        }

        // ==========================================
        // FASE A: VECTOR STD
        // ==========================================
        {
            std::vector<uint64_t> v_std;
            
            // BUILD (Sort)
            run_test(csv_file, "Vector", p, N, "BUILD", [&](){
                v_std = dataset; // Copia
                std::sort(v_std.begin(), v_std.end());
            }, v_std.capacity() * 8);

            // INSERT
            run_test(csv_file, "Vector", p, N, "INSERT", [&](){
                for(auto x : queries_hit) vec_insert(v_std, x);
            }, v_std.capacity() * sizeof(uint64_t));

            // SEARCH
            run_test(csv_file, "Vector", p, N, "SEARCH_HIT", [&](){
                volatile long long t=0; for(auto x : queries_hit) t += vec_search(v_std, x);
            });

            // DELETE
            run_test(csv_file, "Vector", p, N, "DELETE", [&](){
                for(auto x : queries_hit) vec_erase(v_std, x);
            });

            std::vector<uint64_t>().swap(v_std); // LIBERAR RAM
            std::cout << "   [Memoria Vector liberada]\n";
        }

        // ==========================================
        // FASE B: SUCCINT LOG (SuccintArray.h)
        // ==========================================
        {
            SuccintArray<uint64_t>* s_log = nullptr;

            run_test(csv_file, "Succint_Log", p, N, "BUILD", [&](){
                s_log = new SuccintArray<uint64_t>(dataset); 
            });

            if (s_log) {
                size_t mem = s_log->size_in_bytes();
                csv_file << "Succint_Log," << p << "," << N << ",MEMORY,0," << mem << "\n";

                run_test(csv_file, "Succint_Log", p, N, "INSERT", [&](){
                    for(auto x : queries_hit) s_log->insert(x);
                },s_log->size_in_bytes());


                run_test(csv_file, "Succint_Log", p, N, "SEARCH_HIT", [&](){
                    volatile long long t=0; for(auto x : queries_hit) t += s_log->bbsearch(x);
                });
                run_test(csv_file, "Succint_Log", p, N, "DELETE", [&](){
                    for(auto x : queries_hit) s_log->erase(x);
                });

                delete s_log; // LIBERAR RAM
                std::cout << "   [Memoria Log liberada]\n";
            }
        }

        // ==========================================
        // FASE C: SUCCINT OP (SuccintArraysqrt.h)
        // ==========================================
        {
            SuccintArraysqrt<uint64_t>* s_sqrt = nullptr;

            run_test(csv_file, "Succint_Sqrt", p, N, "BUILD", [&](){
                s_sqrt = new SuccintArraysqrt<uint64_t>(dataset); 
            });

            if (s_sqrt) {
                size_t mem = s_sqrt->size_in_bytes();
                csv_file << "Succint_Sqrt," << p << "," << N << ",MEMORY,0," << mem << "\n";

                run_test(csv_file, "Succint_Sqrt", p, N, "INSERT", [&](){
                    for(auto x : queries_hit) s_sqrt->insert(x);
                },s_sqrt->size_in_bytes());
                run_test(csv_file, "Succint_Sqrt", p, N, "SEARCH_HIT", [&](){
                    volatile long long t=0; for(auto x : queries_hit) t += s_sqrt->bbsearch(x);
                });
                run_test(csv_file, "Succint_Sqrt", p, N, "DELETE", [&](){
                    for(auto x : queries_hit) s_sqrt->erase(x);
                });

                delete s_sqrt; // LIBERAR RAM
                std::cout << "   [Memoria Op liberada]\n";
            }
        }

        // ==========================================
        // FASE D: SUCCINT SIMPLE (succintArraySimple.h)
        // ==========================================
        {
            SuccintArraySimple<uint64_t>* s_simple = nullptr;

            run_test(csv_file, "Succint_Simple", p, N, "BUILD", [&](){
                s_simple = new SuccintArraySimple<uint64_t>(dataset); 
            });

            if (s_simple) {
                size_t mem = s_simple->size_in_bytes();
                csv_file << "Succint_Simple," << p << "," << N << ",MEMORY,0," << mem << "\n";

                run_test(csv_file, "Succint_Simple", p, N, "INSERT", [&](){
                    for(auto x : queries_hit) s_simple->insert(x);
                },s_simple->size_in_bytes());
                run_test(csv_file, "Succint_Simple", p, N, "SEARCH_HIT", [&](){
                    volatile long long t=0; for(auto x : queries_hit) t += s_simple->bbsearch(x);
                });
                run_test(csv_file, "Succint_Simple", p, N, "DELETE", [&](){
                    for(auto x : queries_hit) s_simple->erase(x);
                });

                delete s_simple; // LIBERAR RAM
                std::cout << "   [Memoria Simple liberada]\n";
            }
        }
        
        // Limpiar dataset base
        std::vector<uint64_t>().swap(dataset); 
    }

    csv_file.close();
    std::cout << "\n=== BENCHMARK FINALIZADO ===\n";
    return 0;
}