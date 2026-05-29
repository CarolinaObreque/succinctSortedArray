#include <iostream>
#include <vector>
#include <algorithm>
#include <random>
#include <chrono>
#include <fstream>
#include <unordered_set>

#include "../../VersionFinal/modificaciones/succintArrayop.hpp"
#include "../Ordenamiento/include/generateDist.hpp"

using namespace std;
using namespace std::chrono;

using T = uint64_t;
using uint128= BigUInt<16>;

static mt19937_64 rng(123456);

// ======================================================
// Generar datos únicos ordenados
// ======================================================

vector<T> generar_datos_uni(size_t n) {
    unordered_set<T> usados;
    vector<T> datos;

    datos.reserve(n);

    uniform_int_distribution<T> dist(0, numeric_limits<T>::max());

    while (datos.size() < n) {
        T x = dist(rng);

        if (usados.insert(x).second) {
            datos.push_back(x);
        }
    }

    sort(datos.begin(), datos.end());

    return datos;
}

// ======================================================
// Benchmark
// ======================================================

int main() {

    vector<size_t> tamanos = {
        10,
        //1000,
        //10000,
        //100000,
        //1000000
    };

    

    for (size_t n : tamanos) {

        cout << "\n====================================\n";
        cout << "N = " << n << endl;
        cout << "====================================\n";

        auto datos_uniforme = generar_datos_uni(n);
        auto datos_normal= generarDatos<T>(n, Distribucion::Normal);
        auto datos_normal_alta= generarDatos<T>(n, Distribucion::NormalAlta);
        auto datos_log_normal= generarDatos<T>(n, Distribucion::LogNormal);
    

         vector<T> datos = datos_uniforme; // Cambia aquí para probar otras distribuciones
        sort(datos.begin(), datos.end());
        

        // ==================================================
        // SUCCINCT ARRAY
        // ==================================================

        SuccintArraysqrt<T> sa;

        // INSERT SA

        auto start = high_resolution_clock::now();

        for (auto x : datos) {
            sa.insert(x);
        }
        sa.resize_overhead();
        auto end = high_resolution_clock::now();

        double tiempo_insert_sa =
            duration<double, milli>(end - start).count();

        size_t memoria_sa = sa.size_in_bytes();
        

        sa.debug_print();
        sa.debug_stats();

        SuccintArraysqrt<uint128> sa2(sa);
        sa2.insert(generarBigUInt<16>(Distribucion::Uniforme));
        sa2.debug_print_partitions();
        sa2.debug_stats();
        // SEARCH HIT SA

        
        bool ok = true;

        start = high_resolution_clock::now();

        for (auto x : datos) {
            if (sa.bbsearch(x) != -1) {
                ok = false;
            }
        }

        end = high_resolution_clock::now();

        double tiempo_hit_sa =
            duration<double, milli>(end - start).count();

        
        cout << "Search hit correctos: " << ok << endl;

        // SEARCH MISS SA
        //sa.debug_print_partitions();
        ok = true;

        start = high_resolution_clock::now();

        for (auto x : datos) {
            if (sa.bbsearch(x + 1) == -1) {
                ok = false;
            }
        }

        end = high_resolution_clock::now();

        double tiempo_miss_sa =
            duration<double, milli>(end - start).count();

        

        cout << "Search miss correctos: " << ok << endl;

        // DELETE SA

        start = high_resolution_clock::now();

        for (size_t i = 0; i < datos.size(); i += 2) {
            sa.delete_value(datos[i]);
        }

        end = high_resolution_clock::now();

        double tiempo_delete_sa =
            duration<double, milli>(end - start).count();


        sa.resize_overhead();
        memoria_sa = sa.size_in_bytes();

        sa.debug_print();
        sa.debug_stats();

        // ==================================================
        // VERIFICACIÓN FINAL
        // ==================================================

        //bool bien = true;

        //for (size_t i = 0; i < datos.size(); ++i) {

        //    if (i % 2 == 0) {

        //        if (sa.bbsearch(datos[i])!=1) {
        //            bien = false;
        //        }

        //    } else {

        //        if (sa.bbsearch(datos[i])==-1) {
        //            bien = false;
        //        }
        //    }
        //}

        //cout << "Delete correcto: " << bien << endl;
    }


    cout << "\nBenchmark terminado.\n";

    return 0;
}