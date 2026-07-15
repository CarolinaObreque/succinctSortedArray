#include <iostream>
#include <vector>
#include <set>
#include <algorithm>
#include <random>
#include <fstream>
#include <string>
#include <cstdint>
#include <cmath>
#include <chrono>
#include <iomanip>
#include <type_traits>
#include <cstring>

#include "../../include/SuccinctArray.hpp"

#include "../../include/bigUInts/BigUInt.hpp"

using namespace std;

// ======================================================
// TIPOS Y ANCHOS
// ======================================================

using UInt128 = unsigned __int128;
using UInt192 = BigUInt<24>;
using UInt256 = BigUInt<32>;

template<typename T> constexpr int bitWidth();
template<> constexpr int bitWidth<uint64_t>() { return 64;  }
template<> constexpr int bitWidth<UInt128>()  { return 128; }
template<> constexpr int bitWidth<UInt192>()  { return 192; }
template<> constexpr int bitWidth<UInt256>()  { return 256; }

template<typename T> constexpr int byteWidth() { return bitWidth<T>() / 8; }

// Para operaciones dinámicas, mantener un std::vector ordenado es O(N^2).
// Limitamos maxExp a 17 (131,072 elementos) para que el benchmark termine
// en un tiempo razonable, dado el costo cuadrático del std::vector.
template<typename T> constexpr size_t maxExp();
template<> constexpr size_t maxExp<uint64_t>() { return 20; } 
template<> constexpr size_t maxExp<UInt128>()  { return 20; }  
template<> constexpr size_t maxExp<UInt192>()  { return 20; } 
template<> constexpr size_t maxExp<UInt256>()  { return 20; } 

// ======================================================
// RNG GLOBAL
// ======================================================

static random_device rd_dev;
static mt19937_64 gen(42); 

// ======================================================
// DISTRIBUCIONES 
// ======================================================

enum class Dist { Uniforme_Completa, Uniforme_Por_Byte, Pareto, Sesgada_Maximo };

string nombreDist(Dist d) {
    switch(d) {
        case Dist::Uniforme_Completa: return "uniforme_completa";
        case Dist::Uniforme_Por_Byte: return "uniforme_por_byte";
        case Dist::Pareto:            return "pareto";
        case Dist::Sesgada_Maximo:    return "sesgada_maximo";
    }
    return "?";
}

int bytesActivos(int totalBytes, Dist dist) {
    switch(dist) {
        case Dist::Uniforme_Completa: return totalBytes;
        case Dist::Uniforme_Por_Byte: {
            uniform_int_distribution<int> d(1, totalBytes);
            return d(gen);
        }
        case Dist::Pareto: {
            uniform_real_distribution<double> u(0.0, 1.0);
            double x = 1.0 / pow(u(gen), 1.0 / 1.5);
            return clamp((int)x, 1, totalBytes);
        }
        case Dist::Sesgada_Maximo: {
            uniform_real_distribution<double> u(0.0, 1.0);
            double x = 1.0 / pow(u(gen), 1.0 / 1.5); 
            int shift = (int)x - 1;                  
            return clamp(totalBytes - shift, 1, totalBytes);
        }
    }
    return totalBytes;
}

template<typename T> T generarValor(Dist dist);

template<> uint64_t generarValor<uint64_t>(Dist dist) {
    uint64_t value = 0;
    int n = bytesActivos(byteWidth<uint64_t>(), dist);
    uniform_int_distribution<uint16_t> byte_dist(0, 255);
    for (int i = 0; i < n; i++) ((uint8_t*)&value)[i] = (uint8_t)byte_dist(gen);
    return value;
}

template<> UInt128 generarValor<UInt128>(Dist dist) {
    UInt128 value = 0;
    int n = bytesActivos(byteWidth<UInt128>(), dist);
    uniform_int_distribution<uint16_t> byte_dist(0, 255);
    for (int i = 0; i < n; i++) value |= ((UInt128)(uint8_t)byte_dist(gen) << (i * 8));
    return value;
}

template<size_t NBYTES> BigUInt<NBYTES> generarBigUInt(Dist dist) {
    BigUInt<NBYTES> value;
    int n = bytesActivos((int)NBYTES, dist);
    uniform_int_distribution<uint16_t> byte_dist(0, 255);
    for (int i = 0; i < n; i++) value.data[i] = (uint8_t)byte_dist(gen);
    return value;
}

template<> UInt192 generarValor<UInt192>(Dist dist) { return generarBigUInt<24>(dist); }
template<> UInt256 generarValor<UInt256>(Dist dist) { return generarBigUInt<32>(dist); }

template<typename T> vector<T> generarDatos(size_t n, Dist dist) {
    vector<T> datos;
    datos.reserve(n);
    for (size_t i = 0; i < n; i++) datos.push_back(generarValor<T>(dist));
    return datos;
}

// ======================================================
// BENCHMARK DE OPERACIONES
// ======================================================

template<typename T>
void benchmark_operations(ofstream& csv_ops, ofstream& csv_space, const string& dist_nombre, const vector<T>& datos, const vector<T>& datos_extra)
{
    size_t total_n = datos.size();
    size_t batch_size = max<size_t>(100, total_n / 50); // 50 snapshots
    int key_bytes = byteWidth<T>();

    auto emit_ops = [&](const string& structure, const string& op, size_t n_curr, double lat_ns) {
        csv_ops << structure << "," << op << "," << n_curr << "," 
                << key_bytes << "," << dist_nombre << "," << fixed << setprecision(2) << lat_ns << "\n";
    };

    auto emit_space = [&](const string& structure, size_t n_curr, size_t bytes) {
        double bits_por_elem = (bytes * 8.0) / n_curr;
        csv_space << structure << "," << n_curr << "," 
                  << key_bytes << "," << dist_nombre << "," << fixed << setprecision(2) << bits_por_elem << "\n";
    };

    // ---------------------------------------------------------
    // 1. std::vector (sorted)
    // ---------------------------------------------------------
    {
        vector<T> v;
        v.reserve(total_n);
        
        // INSERT
        for (size_t b = 0; b < total_n; b += batch_size) {
            size_t end = min(b + batch_size, total_n);
            auto t0 = chrono::high_resolution_clock::now();
            for(size_t i = b; i < end; i++) {
                auto it = lower_bound(v.begin(), v.end(), datos[i]);
                v.insert(it, datos[i]);
            }
            auto t1 = chrono::high_resolution_clock::now();
            double avg_lat = chrono::duration<double, std::nano>(t1 - t0).count() / (end - b);
            emit_ops("std::vector", "insert", end, avg_lat);
            emit_space("std::vector", end, v.capacity() * sizeof(T));
        }

        // SEARCH
        for (size_t b = 0; b < total_n; b += batch_size) {
            size_t end = min(b + batch_size, total_n);
            auto t0 = chrono::high_resolution_clock::now();
            for(size_t i = b; i < end; i++) {
                volatile auto it = lower_bound(v.begin(), v.end(), datos[i]);
                (void)it; 
            }
            auto t1 = chrono::high_resolution_clock::now();
            double avg_lat = chrono::duration<double, std::nano>(t1 - t0).count() / (end - b);
            emit_ops("std::vector", "search", total_n, avg_lat);
        }

        // ACCESS
        for (size_t b = 0; b < total_n; b += batch_size) {
            size_t end = min(b + batch_size, total_n);
            auto t0 = chrono::high_resolution_clock::now();
            for(size_t i = b; i < end; i++) {
                volatile auto val = v[i];
                (void)val;
            }
            auto t1 = chrono::high_resolution_clock::now();
            double avg_lat = chrono::duration<double, std::nano>(t1 - t0).count() / (end - b);
            emit_ops("std::vector", "access", total_n, avg_lat);
        }

        // DELETE
        for (size_t b = 0; b < total_n; b += batch_size) {
            size_t end = min(b + batch_size, total_n);
            auto t0 = chrono::high_resolution_clock::now();
            for(size_t i = b; i < end; i++) {
                auto it = lower_bound(v.begin(), v.end(), datos[i]);
                if (it != v.end() && *it == datos[i]) v.erase(it);
            }
            auto t1 = chrono::high_resolution_clock::now();
            double avg_lat = chrono::duration<double, std::nano>(t1 - t0).count() / (end - b);
            emit_ops("std::vector", "delete", total_n - end, avg_lat);
            emit_space("std::vector", total_n - end, v.capacity() * sizeof(T));
        }
    }

    // ---------------------------------------------------------
    // 2. std::multiset
    // ---------------------------------------------------------
    {
        multiset<T> ms;
        
        // INSERT
        for (size_t b = 0; b < total_n; b += batch_size) {
            size_t end = min(b + batch_size, total_n);
            auto t0 = chrono::high_resolution_clock::now();
            for(size_t i = b; i < end; i++) ms.insert(datos[i]);
            auto t1 = chrono::high_resolution_clock::now();
            double avg_lat = chrono::duration<double, std::nano>(t1 - t0).count() / (end - b);
            emit_ops("std::multiset", "insert", end, avg_lat);
            
            size_t approx_bytes = end * (sizeof(void*)*3 + sizeof(bool) + 7 + sizeof(T));
            emit_space("std::multiset", end, approx_bytes);
        }

        // SEARCH
        for (size_t b = 0; b < total_n; b += batch_size) {
            size_t end = min(b + batch_size, total_n);
            auto t0 = chrono::high_resolution_clock::now();
            for(size_t i = b; i < end; i++) {
                volatile auto it = ms.find(datos[i]);
                (void)it;
            }
            auto t1 = chrono::high_resolution_clock::now();
            double avg_lat = chrono::duration<double, std::nano>(t1 - t0).count() / (end - b);
            emit_ops("std::multiset", "search", total_n, avg_lat);
        }

        // DELETE
        for (size_t b = 0; b < total_n; b += batch_size) {
            size_t end = min(b + batch_size, total_n);
            auto t0 = chrono::high_resolution_clock::now();
            for(size_t i = b; i < end; i++) {
                auto it = ms.find(datos[i]);
                if (it != ms.end()) ms.erase(it);
            }
            auto t1 = chrono::high_resolution_clock::now();
            double avg_lat = chrono::duration<double, std::nano>(t1 - t0).count() / (end - b);
            emit_ops("std::multiset", "delete", total_n - end, avg_lat);
            emit_space("std::multiset", total_n - end, ms.size() * (sizeof(void*)*3 + sizeof(bool) + 7 + sizeof(T)));
        }
    }

    // ---------------------------------------------------------
    // 3. SuccinctArray
    // ---------------------------------------------------------
    {
        SuccinctArray<T> sa;
        
        // INSERT
        for (size_t b = 0; b < total_n; b += batch_size) {
            size_t end = min(b + batch_size, total_n);
            auto t0 = chrono::high_resolution_clock::now();
            for(size_t i = b; i < end; i++) sa.insert(datos[i]);
            auto t1 = chrono::high_resolution_clock::now();
            double avg_lat = chrono::duration<double, std::nano>(t1 - t0).count() / (end - b);
            emit_ops("SuccinctArray", "insert", end, avg_lat);
            emit_space("SuccinctArray", end, sa.size_in_bytes());
        }

        // SEARCH
        for (size_t b = 0; b < total_n; b += batch_size) {
            size_t end = min(b + batch_size, total_n);
            auto t0 = chrono::high_resolution_clock::now();
            for(size_t i = b; i < end; i++) {
                volatile auto idx = sa.bbsearch(datos[i]);
                (void)idx;
            }
            auto t1 = chrono::high_resolution_clock::now();
            double avg_lat = chrono::duration<double, std::nano>(t1 - t0).count() / (end - b);
            emit_ops("SuccinctArray", "search", total_n, avg_lat);
        }

        // ACCESS
        for (size_t b = 0; b < total_n; b += batch_size) {
            size_t end = min(b + batch_size, total_n);
            auto t0 = chrono::high_resolution_clock::now();
            for(size_t i = b; i < end; i++) {
                volatile auto val = sa.lookup(i);
                (void)val;
            }
            auto t1 = chrono::high_resolution_clock::now();
            double avg_lat = chrono::duration<double, std::nano>(t1 - t0).count() / (end - b);
            emit_ops("SuccinctArray", "access", total_n, avg_lat);
        }

        // DELETE
        for (size_t b = 0; b < total_n; b += batch_size) {
            size_t end = min(b + batch_size, total_n);
            auto t0 = chrono::high_resolution_clock::now();
            for(size_t i = b; i < end; i++) {
                sa.delete_value(datos[i]);
            }
            auto t1 = chrono::high_resolution_clock::now();
            double avg_lat = chrono::duration<double, std::nano>(t1 - t0).count() / (end - b);
            emit_ops("SuccinctArray", "delete", total_n - end, avg_lat);
            emit_space("SuccinctArray", total_n - end, sa.size_in_bytes());
        }
    }

    // ---------------------------------------------------------
    // 4. SuccinctArray (Prebuilt)
    // ---------------------------------------------------------
    {
        // 1. Construcción Masiva (Bulk Load)
        auto t_build_start = chrono::high_resolution_clock::now();
        SuccinctArray<T> sa(datos); 
        auto t_build_end = chrono::high_resolution_clock::now();
        double build_time = chrono::duration<double, std::nano>(t_build_end - t_build_start).count();
        emit_ops("SuccinctArray_Prebuilt", "build", total_n, build_time / total_n);
        
        emit_space("SuccinctArray_Prebuilt", total_n, sa.size_in_bytes());

        // 2. INSERT (Insertar nuevos datos sobre la estructura ya organizada)
        for (size_t b = 0; b < total_n; b += batch_size) {
            size_t end = min(b + batch_size, total_n);
            auto t0 = chrono::high_resolution_clock::now();
            for(size_t i = b; i < end; i++) sa.insert(datos_extra[i]);
            auto t1 = chrono::high_resolution_clock::now();
            double avg_lat = chrono::duration<double, std::nano>(t1 - t0).count() / (end - b);
            
            emit_ops("SuccinctArray_Prebuilt", "insert", total_n + end, avg_lat);
            emit_space("SuccinctArray_Prebuilt", total_n + end, sa.size_in_bytes());
        }

        // 3. SEARCH (Buscamos elementos originales)
        for (size_t b = 0; b < total_n; b += batch_size) {
            size_t end = min(b + batch_size, total_n);
            auto t0 = chrono::high_resolution_clock::now();
            for(size_t i = b; i < end; i++) {
                volatile auto idx = sa.bbsearch(datos[i]);
                (void)idx;
            }
            auto t1 = chrono::high_resolution_clock::now();
            double avg_lat = chrono::duration<double, std::nano>(t1 - t0).count() / (end - b);
            emit_ops("SuccinctArray_Prebuilt", "search", total_n * 2, avg_lat);
        }

        // 4. ACCESS
        for (size_t b = 0; b < total_n; b += batch_size) {
            size_t end = min(b + batch_size, total_n);
            auto t0 = chrono::high_resolution_clock::now();
            for(size_t i = b; i < end; i++) {
                volatile auto val = sa.lookup(i); 
                (void)val;
            }
            auto t1 = chrono::high_resolution_clock::now();
            double avg_lat = chrono::duration<double, std::nano>(t1 - t0).count() / (end - b);
            emit_ops("SuccinctArray_Prebuilt", "access", total_n * 2, avg_lat);
        }

        // 5. DELETE (Borramos los elementos extra insertados)
        for (size_t b = 0; b < total_n; b += batch_size) {
            size_t end = min(b + batch_size, total_n);
            auto t0 = chrono::high_resolution_clock::now();
            for(size_t i = b; i < end; i++) {
                sa.delete_value(datos_extra[i]);
            }
            auto t1 = chrono::high_resolution_clock::now();
            double avg_lat = chrono::duration<double, std::nano>(t1 - t0).count() / (end - b);
            emit_ops("SuccinctArray_Prebuilt", "delete", (total_n * 2) - end, avg_lat);
            emit_space("SuccinctArray_Prebuilt", (total_n * 2) - end, sa.size_in_bytes());
        }
    }
}

template<typename T>
void ejecutarBenchmarksOps(ofstream& csv_ops, ofstream& csv_space)
{
    // Solo un par de distribuciones para no tardar una eternidad
    for (Dist dist : { Dist::Uniforme_Completa, Dist::Uniforme_Por_Byte, Dist::Pareto })
    {
        string dist_nombre = nombreDist(dist);
        size_t n = 1ULL << maxExp<T>(); 
        cout << "  [" << byteWidth<T>() << "B] n=2^" << maxExp<T>() << " dist=" << dist_nombre << endl;
        auto datos = generarDatos<T>(n, dist);
        auto datos_extra = generarDatos<T>(n, dist);
        
        // Mezclamos los datos generados para que las inserciones sean en orden aleatorio
        // y ninguna estructura tenga ventajas de "inserción al final" en memoria cache.
        shuffle(datos.begin(), datos.end(), gen);
        shuffle(datos_extra.begin(), datos_extra.end(), gen);
        
        benchmark_operations<T>(csv_ops, csv_space, dist_nombre, datos, datos_extra);
    }
}

// ======================================================
// MAIN
// ======================================================

int main()
{
    ofstream csv_ops("resultados_operaciones.csv");
    csv_ops << "structure,operation,n_current,key_bytes,distribution,latency_ns\n";

    ofstream csv_space("resultados_espacio_tiempo.csv");
    csv_space << "structure,n_current,key_bytes,distribution,bits_per_element_at_n\n";

    cout << "=== Evaluando Operaciones para uint64_t ===" << endl;
    ejecutarBenchmarksOps<uint64_t>(csv_ops, csv_space);

    cout << "=== Evaluando Operaciones para UInt128 ===" << endl;
    ejecutarBenchmarksOps<UInt128>(csv_ops, csv_space);

    cout << "=== Evaluando Operaciones para UInt192 ===" << endl;
    ejecutarBenchmarksOps<UInt192>(csv_ops, csv_space);

    cout << "=== Evaluando Operaciones para UInt256 ===" << endl;
    ejecutarBenchmarksOps<UInt256>(csv_ops, csv_space);

    csv_ops.close();
    csv_space.close();
    cout << "Listo. Resultados en resultados_operaciones.csv y resultados_espacio_tiempo.csv" << endl;
    return 0;
}
