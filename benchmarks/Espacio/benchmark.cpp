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

#if defined(HAVE_SDSL)
    #include <sdsl/vectors.hpp>
    #include <sdsl/dac_vector.hpp>
    #include <sdsl/vlc_vector.hpp>
    #include <sdsl/enc_vector.hpp>
#endif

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

template<typename T> constexpr size_t maxExp();
template<> constexpr size_t maxExp<uint64_t>() { return 25; } 
template<> constexpr size_t maxExp<UInt128>()  { return 25; }  
template<> constexpr size_t maxExp<UInt192>()  { return 25; } 
template<> constexpr size_t maxExp<UInt256>()  { return 25; } 


// ======================================================
// RNG GLOBAL
// ======================================================

static random_device rd_dev;
static mt19937_64 gen(42); // Semilla fija para reproducibilidad

// ======================================================
// DISTRIBUCIONES
// ======================================================

enum class Dist {
    Uniforme_Completa,
    Uniforme_Por_Byte,
    Pareto,
    Sesgada_Maximo
};

string nombreDist(Dist d) {
    switch(d) {
        case Dist::Uniforme_Completa: return "uniforme_completa";
        case Dist::Uniforme_Por_Byte: return "uniforme_por_byte";
        case Dist::Pareto:            return "pareto";
        case Dist::Sesgada_Maximo:    return "sesgada_maximo";
    }
    return "?";
}

int bytesActivos(int totalBytes, Dist dist)
{
    switch(dist)
    {
        case Dist::Uniforme_Completa:
            return totalBytes;
        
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

// ======================================================
// GENERADORES
// ======================================================

template<typename T>
T generarValor(Dist dist);

template<>
uint64_t generarValor<uint64_t>(Dist dist)
{
    uint64_t value = 0;
    int n = bytesActivos(byteWidth<uint64_t>(), dist);
    uniform_int_distribution<uint16_t> byte_dist(0, 255);
    for (int i = 0; i < n; i++)
        ((uint8_t*)&value)[i] = (uint8_t)byte_dist(gen);
    return value;
}

template<>
UInt128 generarValor<UInt128>(Dist dist)
{
    UInt128 value = 0;
    int n = bytesActivos(byteWidth<UInt128>(), dist);
    uniform_int_distribution<uint16_t> byte_dist(0, 255);
    for (int i = 0; i < n; i++) {
        UInt128 b = (uint8_t)byte_dist(gen);
        value |= (b << (i * 8));
    }
    return value;
}

template<size_t NBYTES>
BigUInt<NBYTES> generarBigUInt(Dist dist)
{
    BigUInt<NBYTES> value;
    int n = bytesActivos((int)NBYTES, dist);
    uniform_int_distribution<uint16_t> byte_dist(0, 255);
    for (int i = 0; i < n; i++)
        value.data[i] = (uint8_t)byte_dist(gen);
    return value;
}

template<> UInt192 generarValor<UInt192>(Dist dist) { return generarBigUInt<24>(dist); }
template<> UInt256 generarValor<UInt256>(Dist dist) { return generarBigUInt<32>(dist); }

template<typename T>
vector<T> generarDatos(size_t n, Dist dist)
{
    vector<T> datos;
    datos.reserve(n);
    for (size_t i = 0; i < n; i++)
        datos.push_back(generarValor<T>(dist));
    return datos;
}

// ======================================================
// ANÁLISIS DE CLAVES (MÁXIMO Y PROMEDIO DE BYTES)
// ======================================================

template<typename T>
int activeBytes(const T& val) {
    if constexpr (is_same_v<T, uint64_t>) {
        if (val == 0) return 1;
        return (64 - __builtin_clzll(val) + 7) / 8;
    } else if constexpr (is_same_v<T, UInt128>) {
        uint64_t hi = (uint64_t)(val >> 64);
        if (hi != 0) {
            return 8 + ((64 - __builtin_clzll(hi) + 7) / 8);
        }
        uint64_t lo = (uint64_t)(val & 0xFFFFFFFFFFFFFFFFULL);
        if (lo == 0) return 1;
        return (64 - __builtin_clzll(lo) + 7) / 8;
    } else {
        // BigUInt
        for (int i = byteWidth<T>() - 1; i >= 0; i--) {
            if (val.data[i] != 0) return i + 1;
        }
        return 1;
    }
}

template<typename T>
void analyze_keys(const vector<T>& data, int& max_kb, double& avg_kb) {
    max_kb = 0;
    double sum = 0;
    for (const auto& v : data) {
        int b = activeBytes(v);
        if (b > max_kb) max_kb = b;
        sum += b;
    }
    avg_kb = sum / data.size();
}

// ======================================================
// BENCHMARK DE ESPACIO
// ======================================================

template<typename T>
void benchmark_espacio(
    ofstream& csv,
    const string& dist_nombre,
    const vector<T>& datos)
{
    size_t n = datos.size();
    
    int max_key_bytes;
    double avg_key_bytes;
    analyze_keys(datos, max_key_bytes, avg_key_bytes);

    auto emit = [&](const string& nombre, size_t bytes, double time_ms) {
        double bits_por_elem = (bytes * 8.0) / n;
        csv << nombre << ","
            << dist_nombre << ","
            << n << ","
            << max_key_bytes << ","
            << fixed << setprecision(2) << avg_key_bytes << ","
            << bytes << ","
            << fixed << setprecision(2) << bits_por_elem << ","
            << fixed << setprecision(2) << time_ms << "\n";
    };

    // 1. vector
    emit("vector", n * sizeof(T), 0.0);
#if defined(HAVE_SDSL)
    // 2. SDSL (solo soportado para 64 bits)
    if constexpr (is_same_v<T, uint64_t>) {
        {
            auto t0 = chrono::high_resolution_clock::now();
            sdsl::int_vector<> iv(n);
            for (size_t i = 0; i < n; i++) iv[i] = datos[i];
            sdsl::util::bit_compress(iv);
            auto t1 = chrono::high_resolution_clock::now();
            emit("sdsl::int_vector", sdsl::size_in_bytes(iv), chrono::duration<double, milli>(t1 - t0).count());
        }
        {
            auto t0 = chrono::high_resolution_clock::now();
            sdsl::dac_vector<> dac(datos);
            auto t1 = chrono::high_resolution_clock::now();
            emit("sdsl::dac_vector", sdsl::size_in_bytes(dac), chrono::duration<double, milli>(t1 - t0).count());
        }
        {
            auto t0 = chrono::high_resolution_clock::now();
            sdsl::vlc_vector<> vlc(datos);
            auto t1 = chrono::high_resolution_clock::now();
            emit("sdsl::vlc_vector", sdsl::size_in_bytes(vlc), chrono::duration<double, milli>(t1 - t0).count());
        }
    }
#endif

    // 3. SuccinctArray
    {
        auto t0 = chrono::high_resolution_clock::now();
        SuccinctArray<T> sa(datos);
        auto t1 = chrono::high_resolution_clock::now();
        double time_ms = chrono::duration<double, milli>(t1 - t0).count();
        emit("SuccinctArray_total", sa.size_in_bytes(), time_ms);
        emit("SuccinctArray_items", sa.size_in_items(), time_ms);
    }
}

template<typename T>
void ejecutarBenchmarksParaTipo(ofstream& csv)
{
    for (Dist dist : { Dist::Uniforme_Completa, Dist::Uniforme_Por_Byte, Dist::Pareto, Dist::Sesgada_Maximo })
    {
        string dist_nombre = nombreDist(dist);
        for (size_t exp = 10; exp <= maxExp<T>(); exp++)
        {
            size_t n = 1ULL << exp;
            cout << "  [" << byteWidth<T>() << "B] n=2^" << exp << " dist=" << dist_nombre << endl;
            auto datos = generarDatos<T>(n, dist);
            benchmark_espacio<T>(csv, dist_nombre, datos);
        }
    }
}

// ======================================================
// MAIN
// ======================================================

int main()
{
    ofstream csv("resultados_espacio.csv");
    csv << "structure,distribution,n,max_key_bytes,avg_key_bytes,total_size_bytes,bits_per_element,build_time_ms\n";

    cout << "=== Evaluando Espacio para uint64_t ===" << endl;
    ejecutarBenchmarksParaTipo<uint64_t>(csv);

    cout << "=== Evaluando Espacio para UInt128 ===" << endl;
    ejecutarBenchmarksParaTipo<UInt128>(csv);

    cout << "=== Evaluando Espacio para UInt192 ===" << endl;
    ejecutarBenchmarksParaTipo<UInt192>(csv);

    cout << "=== Evaluando Espacio para UInt256 ===" << endl;
    ejecutarBenchmarksParaTipo<UInt256>(csv);

    csv.close();
    cout << "Listo. Resultados en resultados_espacio.csv" << endl;
    return 0;
}