#include <iostream>
#include <vector>
#include <array>
#include <algorithm>
#include <chrono>
#include <random>
#include <fstream>
#include <string>
#include <cstdint>
#include <cstring>
#include <limits>
#include <cmath>
#include <type_traits>

#include <sys/resource.h>   // getrusage: memoria pico (RSS) del proceso

#include "../../include/cpu_power_monitor.hpp"
#if defined(HAVE_BOOST)
    #include <boost/sort/pdqsort/pdqsort.hpp>
    #include <boost/sort/spreadsort/spreadsort.hpp>
#endif
#include "../../include/SuccinctArray.hpp"
#include "../../include/bigUInts/BigUInt.hpp"

// ------------------------------------------------------------------
// Librerías opcionales de terceros.
// Se activan solo si se compila con -DHAVE_SKA_SORT / -DHAVE_VQSORT /
// -DHAVE_IPS4O y los headers correspondientes están disponibles.
// Si no están, el benchmark simplemente omite esas filas del CSV
// en vez de fallar la compilación.
// ------------------------------------------------------------------
#if defined(HAVE_SKA_SORT)
    #include "ska_sort.hpp"          // https://github.com/skarupke/ska_sort
#endif
#if defined(HAVE_VQSORT)
    #include "hwy/contrib/sort/vqsort.h"   // google/highway
#endif
// vqsort para 128 bits usa el tipo hwy::uint128_t (no unsigned __int128).
// Requiere conversión explícita y NO se activa por defecto: hay un bug
// reportado (github.com/google/highway/issues/1702) sobre orden incorrecto
// en sorts de 128 bits en ciertas combinaciones de compilador/target.
// Si lo activás, valida siempre is_sorted() antes de confiar en el tiempo.
#if defined(HAVE_VQSORT_128)
    #include "hwy/contrib/sort/vqsort.h"
#endif
#if defined(HAVE_IPS4O)
#warning "IPS4O ACTIVADO"
    #include <ips4o.hpp>           // https://github.com/ips4o/ips4o
#endif

using namespace std;

// ======================================================
// TIPOS
// ======================================================
// 8 bytes  -> uint64_t nativo
// 16 bytes -> unsigned __int128 nativo del compilador (GCC/Clang)
// 24/32    -> BigUInt<N>: arreglo fijo de bytes, sin overhead de
//             aritmética arbitraria. Solo implementa lo que un sort
//             necesita: operator<, ==, !=. No usamos boost::multiprecision
//             aquí porque su operator< pasa por lógica de precisión
//             arbitraria (signo, tamaño de magnitud, etc.) que penaliza
//             a TODOS los algoritmos por igual y esconde el costo real
//             de comparar claves grandes.
// ======================================================

#if !defined(__SIZEOF_INT128__)
    #error "Este benchmark requiere soporte de __int128 (GCC/Clang)."
#endif
using UInt128 = unsigned __int128;



using UInt192 = BigUInt<24>;
using UInt256 = BigUInt<32>;

// ======================================================
// ANCHO LÓGICO EN BITS / BYTES
// ======================================================

template<typename T> constexpr int bitWidth();
template<> constexpr int bitWidth<uint64_t>() { return 64;  }
template<> constexpr int bitWidth<UInt128>()  { return 128; }
template<> constexpr int bitWidth<UInt192>()  { return 192; }
template<> constexpr int bitWidth<UInt256>()  { return 256; }

template<typename T> constexpr int byteWidth() { return bitWidth<T>() / 8; }

// ======================================================
// RANGO DE n POR ANCHO DE CLAVE
// Presupuesto pensado para LOGEN (128 GB RAM). El patrón del benchmark
// mantiene "original" + una copia "datos" viva a la vez (~2x), y el peor
// caso real es spreadsort, que además reserva un buffer auxiliar propio
// del mismo tamaño (~3x en el pico). Con eso en mente:
//   8B  (uint64_t): hasta 2^32 (~34GB por copia, ~103GB en el peor caso
//                    de spreadsort). Al límite de la RAM del nodo — reservá
//                    el nodo completo (--mem=0 / --exclusive en el sbatch)
//                    y monitoreá con `free -h` en la primera corrida.
//   16B (UInt128):   hasta 2^29 (~8.6GB por copia, ~26GB en el peor caso)
//   24B (UInt192):   hasta 2^27 (~3.2GB por copia, ~9.6GB en el peor caso)
//   32B (UInt256):   hasta 2^26 (~2.1GB por copia, ~6.4GB en el peor caso)
// Ajustá estos topes si tu asignación real en el supercomputador es menor.
// ======================================================

template<typename T> constexpr size_t maxExp();
template<> constexpr size_t maxExp<uint64_t>() { return 27; } //32
template<> constexpr size_t maxExp<UInt128>()  { return 27; }  //29
template<> constexpr size_t maxExp<UInt192>()  { return 27; } //27
template<> constexpr size_t maxExp<UInt256>()  { return 27; } //26

// ======================================================
// RNG GLOBAL
// ======================================================

static random_device rd_dev;
static mt19937_64 gen(rd_dev());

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
            // Pareto invertida: concentra la mayoría de los valores en totalBytes
            uniform_real_distribution<double> u(0.0, 1.0);
            double x = 1.0 / pow(u(gen), 1.0 / 1.5); // la mayoría toma un valor cercano a 1
            int shift = (int)x - 1;                  // la mayoría toma un shift de 0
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
// MEMORIA PICO DEL PROCESO
// NOTA: ru_maxrss es un high-water mark de TODO el proceso, no de
// una llamada puntual. Se reporta el valor acumulado hasta ese punto;
// sirve para comparar tendencias entre algoritmos corridos en el
// mismo proceso, no como medición aislada perfecta.
// ======================================================

long memoriaPicoBytes()
{
    struct rusage usage;
    getrusage(RUSAGE_SELF, &usage);
#if defined(__APPLE__)
    return usage.ru_maxrss; // macOS reporta en bytes
#else
    return usage.ru_maxrss * 1024L; // Linux reporta en KB
#endif
}

// ======================================================
// BENCHMARK
// ======================================================

template<typename T, typename Func>
void benchmark(
    ofstream& csv,
    const string& algoritmo,
    const string& dist_nombre,
    const vector<T>& original,
    Func funcion
)
{
    vector<T> datos = original;
    
    // Convertir nombre a algo sin caracteres raros para el nombre del archivo dat
    string alg_clean = algoritmo;
    replace(alg_clean.begin(), alg_clean.end(), ':', '_');
    
    double cpu_j = 0, dram_j = 0;
    CPUPowerBegin(alg_clean.c_str(), 10); // 10ms poll rate
    
    auto inicio = chrono::high_resolution_clock::now();
    funcion(datos);
    auto fin = chrono::high_resolution_clock::now();
    
    CPUPowerEnd(cpu_j, dram_j);
    
    double tiempo_ms = chrono::duration<double, milli>(fin - inicio).count();

    double throughput_meps = (tiempo_ms > 0.0)
        ? (double)datos.size() / (tiempo_ms / 1000.0) / 1e6
        : 0.0;

    csv
        << algoritmo << ","
        << datos.size() << ","
        << byteWidth<T>() << ","
        << dist_nombre << ","
        << tiempo_ms << ","
        << throughput_meps << ","
        << memoriaPicoBytes() << ","
        << sizeof(T) * datos.size() << ","
        << cpu_j << ","
        << dram_j
        << "\n";
}

// ======================================================
// EJECUTAR BENCHMARKS
// Los comparadores disponibles varían según el ancho de T:
//   - uint64_t (8B):  todos los comparadores
//   - UInt128 (16B):  solo comparación genérica (std::sort/pdqsort/ips4o)
//   - UInt192/256:    solo comparación genérica (std::sort/pdqsort/ips4o)
// spreadsort, SkaSort y vqsort están diseñados para tipos enteros
// nativos de hasta 64 bits; no se incluyen por encima de ese ancho
// porque no son aplicables, no porque se hayan descartado.
// ======================================================

template<typename T>
void ejecutarBenchmarks(ofstream& csv, Dist dist)
{
    const string dist_nombre = nombreDist(dist);

    for (size_t exp = 10; exp <= maxExp<T>(); exp++)
    {
        size_t n = 1ULL << exp;
        cout << "  [" << byteWidth<T>() << "B] exp=" << exp
             << "/" << maxExp<T>() << " dist=" << dist_nombre << endl;

        auto datos = generarDatos<T>(n, dist);

        // ---- Comparación genérica: disponible para TODOS los anchos ----
        benchmark<T>(csv, "std::sort", dist_nombre, datos,
            [](auto& v) { sort(v.begin(), v.end()); });
#if defined(HAVE_BOOST)

        benchmark<T>(csv, "pdqsort", dist_nombre, datos,
            [](auto& v) { boost::sort::pdqsort(v.begin(), v.end()); });
#endif

#if defined(HAVE_IPS4O)
        benchmark<T>(csv, "ips4o", dist_nombre, datos,
            [](auto& v) { ips4o::sort(v.begin(), v.end()); });
#endif


        // ---- Solo disponibles para tipos <= 64 bits ----
        if constexpr (is_same_v<T, uint64_t>)
        {
#if defined(HAVE_BOOST)
            benchmark<T>(csv, "spreadsort", dist_nombre, datos,
                [](auto& v) {
                    boost::sort::spreadsort::integer_sort(v.begin(), v.end());
                });
#endif
#if defined(HAVE_SKA_SORT)
            benchmark<T>(csv, "SkaSort", dist_nombre, datos,
                [](auto& v) { ska_sort(v.begin(), v.end()); });
#endif
            }
/*#if defined(HAVE_VQSORT)
            benchmark<T>(csv, "vqsort", dist_nombre, datos,
                [](auto& v) {
                    hwy::VQSort(v.data(), v.size(), hwy::SortAscending());
                });
#endif/
        }

        // ---- vqsort a 128 bits: opcional, requiere validar orden ----
        // hwy::uint128_t no es binariamente equivalente a unsigned __int128
        // en todos los compiladores/targets, así que convertimos explícitamente
        // y verificamos is_sorted() antes de aceptar el resultado (ver nota
        // sobre el issue #1702 de Highway al inicio del archivo).
#if defined(HAVE_VQSORT_128)
        if constexpr (is_same_v<T, UInt128>)
        {
            vector<hwy::uint128_t> conv(datos.size());
            for (size_t i = 0; i < datos.size(); i++) {
                conv[i].lo = (uint64_t)(datos[i] & ~uint64_t(0));
                conv[i].hi = (uint64_t)(datos[i] >> 64);
            }
            auto inicio = chrono::high_resolution_clock::now();
            hwy::VQSort(conv.data(), conv.size(), hwy::SortAscending());
            auto fin = chrono::high_resolution_clock::now();

            bool ordenado = is_sorted(conv.begin(), conv.end(),
                [](const hwy::uint128_t& a, const hwy::uint128_t& b) {
                    return a.hi != b.hi ? a.hi < b.hi : a.lo < b.lo;
                });
            if (!ordenado) {
                cerr << "AVISO: vqsort-128 devolvio un resultado NO ordenado "
                     << "(ver issue #1702). Descartando esta medicion." << endl;
            } else {
                double tiempo_ms = chrono::duration<double, milli>(fin - inicio).count();
                double throughput_meps = (tiempo_ms > 0.0)
                    ? (double)conv.size() / (tiempo_ms / 1000.0) / 1e6 : 0.0;
                csv << "vqsort" << "," << conv.size() << "," << byteWidth<T>() << ","
                    << dist_nombre << "," << tiempo_ms << "," << throughput_meps << ","
                    << memoriaPicoBytes() << "\n";
            }
        }
#endif*/

        // ---- SuccinctArray: build + sort ----
        {
            string alg = "SuccinctArray";
            double cpu_j = 0, dram_j = 0;
            CPUPowerBegin((alg).c_str(), 10); // 10ms poll rate
            auto inicio = chrono::high_resolution_clock::now();
            SuccinctArray<T> sa(datos);
            auto fin = chrono::high_resolution_clock::now();
            CPUPowerEnd(cpu_j, dram_j);
            double tiempo_ms = chrono::duration<double, milli>(fin - inicio).count();
            double throughput_meps = (tiempo_ms > 0.0)
                ? (double)datos.size() / (tiempo_ms / 1000.0) / 1e6
                : 0.0;

            csv
                << "SuccinctArray" << ","
                << sa.size() << ","
                << byteWidth<T>() << ","
                << dist_nombre << ","
                << tiempo_ms << ","
                << throughput_meps << ","
                << memoriaPicoBytes() << ","
                << sa.size_in_bytes() << ","
                << cpu_j << ","
                << dram_j
                << "\n";
        }
    }
}

// ======================================================
// MAIN
// ======================================================

int main()
{
    cout << "=== BENCHMARK DE ENERGIA Y ORDENAMIENTO ===" << endl;
    cout << "Configuracion de hardware detectada:" << endl;
    cout << "uint64_t: " << byteWidth<uint64_t>() << " bytes, hasta n=2^" << maxExp<uint64_t>() << endl;
    cout << "UInt128:  " << byteWidth<UInt128>()  << " bytes, hasta n=2^" << maxExp<UInt128>() << endl;
    cout << "UInt192:  " << byteWidth<UInt192>()  << " bytes, hasta n=2^" << maxExp<UInt192>() << endl;
    cout << "UInt256:  " << byteWidth<UInt256>()  << " bytes, hasta n=2^" << maxExp<UInt256>() << endl;
    cout << "=========================" << endl;

    ofstream csv("resultados_energia.csv");
    // Columnas del CSV
    csv << "algorithm,n,key_bytes,distribution,elapsed_ms,throughput_meps,peak_memory_bytes,bytes,cpu_joules,dram_joules\n";

    for (Dist dist : { Dist::Uniforme_Completa, Dist::Uniforme_Por_Byte, Dist::Pareto, Dist::Sesgada_Maximo })
    {
        cout << "=== Distribucion: " << nombreDist(dist) << " ===" << endl;

        ejecutarBenchmarks<uint64_t>(csv, dist);
        ejecutarBenchmarks<UInt128>(csv, dist);
        ejecutarBenchmarks<UInt192>(csv, dist);
        ejecutarBenchmarks<UInt256>(csv, dist);
    }

    csv.close();
    cout << "Listo. Resultados en resultados_ordenamiento.csv" << endl;
    return 0;
}