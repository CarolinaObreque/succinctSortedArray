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
        1000,
        //10000,
        //100000,
        //1000000
    };

    ofstream csv("benchmark_dinamico.csv");

    csv << "n,estructura,operacion,tiempo_ms,espacio_bytes\n";

    for (size_t n : tamanos) {

        cout << "\n====================================\n";
        cout << "N = " << n << endl;
        cout << "====================================\n";

        auto datos_uniforme = generar_datos_uni(n);
        auto datos_normal= generarDatos<T>(n, Distribucion::Normal);
        auto datos_normal_alta= generarDatos<T>(n, Distribucion::NormalAlta);
        auto datos_log_normal= generarDatos<T>(n, Distribucion::LogNormal);
    

         vector<T> datos = datos_log_normal; // Cambia aquí para probar otras distribuciones
        sort(datos.begin(), datos.end());
        // ==================================================
        // VECTOR
        // ==================================================

        vector<T> vec = datos;
        
        // INSERT VECTOR
        auto start = high_resolution_clock::now();
    

        for (auto x : datos) {
            auto it = lower_bound(vec.begin(), vec.end(), x-1);
            vec.insert(it, x-1);
        }

        

        auto end = high_resolution_clock::now();

        double tiempo_insert_vector =
            duration<double, milli>(end - start).count();

        size_t memoria_vector =
            vec.capacity() * sizeof(T);

        csv << n
            << ",vector"
            << ",insert"
            << "," << tiempo_insert_vector
            << "," << memoria_vector
            << "\n";

        // SEARCH HIT VECTOR

        start = high_resolution_clock::now();

        for (auto x : datos) {
            binary_search(vec.begin(), vec.end(), x);
        }

        end = high_resolution_clock::now();

        double tiempo_hit_vector =
            duration<double, milli>(end - start).count();

        csv << n
            << ",vector"
            << ",search_hit"
            << "," << tiempo_hit_vector
            << "," << memoria_vector
            << "\n";

        // SEARCH MISS VECTOR

        start = high_resolution_clock::now();

        for (auto x : datos) {
            binary_search(vec.begin(), vec.end(), x + 1);
        }

        end = high_resolution_clock::now();

        double tiempo_miss_vector =
            duration<double, milli>(end - start).count();

        csv << n
            << ",vector"
            << ",search_miss"
            << "," << tiempo_miss_vector
            << "," << memoria_vector
            << "\n";

        // DELETE VECTOR

        start = high_resolution_clock::now();

        for (size_t i = 0; i < datos.size(); i += 2) {

            auto it = lower_bound(vec.begin(), vec.end(), datos[i]);

            if (it != vec.end() && *it == datos[i]) {
                vec.erase(it);
            }
        }

        end = high_resolution_clock::now();

        double tiempo_delete_vector =
            duration<double, milli>(end - start).count();

        vec.resize(vec.size()); // Forzar reducción de capacidad

        size_t memoria_nueva =
            vec.capacity() * sizeof(T);

        csv << n
            << ",vector"
            << ",delete"
            << "," << tiempo_delete_vector
            << "," << memoria_nueva
            << "\n";

        // ==================================================
        // SUCCINCT ARRAY
        // ==================================================

        SuccintArraysqrt<T> sa(datos);

        // INSERT SA

        start = high_resolution_clock::now();

        for (auto x : datos) {
            sa.insert(x-1);
        }

        end = high_resolution_clock::now();

        double tiempo_insert_sa =
            duration<double, milli>(end - start).count();

        size_t memoria_sa = sa.size_in_bytes();
        csv << n
            << ",succinct_array"
            << ",insert"
            << "," << tiempo_insert_sa
            << "," << memoria_sa
            << "\n";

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

        csv << n
            << ",succinct_array"
            << ",search_hit"
            << "," << tiempo_hit_sa
            << "," << memoria_sa
            << "\n";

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

        csv << n
            << ",succinct_array"
            << ",search_miss"
            << "," << tiempo_miss_sa
            << "," << memoria_sa
            << "\n";

        cout << "Search miss correctos: " << ok << endl;

        // DELETE SA

        start = high_resolution_clock::now();

        for (size_t i = 0; i < datos.size(); i += 2) {
            sa.delete_value(datos[i]);
        }

        end = high_resolution_clock::now();

        double tiempo_delete_sa =
            duration<double, milli>(end - start).count();


        //sa.resize();
        memoria_sa = sa.size_in_bytes();

        csv << n
            << ",succinct_array"
            << ",delete"
            << "," << tiempo_delete_sa
            << "," << memoria_sa
            << "\n";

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

    csv.close();

    cout << "\nBenchmark terminado.\n";

    return 0;
}