#include <iostream>
#include <vector>
#include <algorithm>
#include <chrono>
#include <random>
#include <fstream>
#include <string>
#include <cstdint>
#include <limits>
#include <cmath>

// Boost
#include <boost/sort/pdqsort/pdqsort.hpp>
#include <boost/sort/spreadsort/spreadsort.hpp>
#include "include/BinUInt.hpp"
#include "../../VersionFinal/modificaciones/succintArrayop.hpp"

using namespace std;

using UInt128 = BigUInt<16>;
using UInt192 = BigUInt<24>;
using UInt256 = BigUInt<32>;

static_assert(sizeof(UInt128) == 16);
static_assert(sizeof(UInt192) == 24);
static_assert(sizeof(UInt256) == 32);

// ======================================================
// RNG GLOBAL
// ======================================================

random_device rd;
mt19937_64 gen(rd());

// ======================================================
// GENERADOR UNIFORME uint64_t
// ======================================================

uint64_t generarUint64()
{
    uniform_int_distribution<uint64_t> dist(
        0,
        numeric_limits<uint64_t>::max()
    );

    return dist(gen);
}

// ======================================================
// GENERADOR POR TIPO
// ======================================================


template<typename T>
T generarValor();


uint64_t generarUint64Normal()
{
    uint64_t value = 0;

    normal_distribution<double> dist(
        4.0,
        2.0
    );

    int bytes_usados =
        (int)dist(gen);

    if(bytes_usados < 1)
        bytes_usados = 1;

    if(bytes_usados > 8)
        bytes_usados = 8;

    uniform_int_distribution<uint16_t>
        byte_dist(0,255);

    for(int i = 0; i < bytes_usados; i++)
    {
        ((uint8_t*)&value)[i] =
            (uint8_t)byte_dist(gen);
    }

    return value;
}

uint64_t generarUint64NormalAlta()
{
    uint64_t value = 0;

    std::normal_distribution<double> dist(
        6.4,
        0.8
    );

    int bytes_usados =
        (int)dist(gen);

    if(bytes_usados < 1)
        bytes_usados = 1;

    if(bytes_usados > 8)
        bytes_usados = 8;

    std::uniform_int_distribution<uint16_t>
        byte_dist(0,255);

    for(int i = 0; i < bytes_usados; i++)
    {
        ((uint8_t*)&value)[i] =
            (uint8_t)byte_dist(gen);
    }

    return value;
}

template<>
uint64_t generarValor<uint64_t>()
{
    //return generarUint64(); 
    //para lognormal
    //lognormal_distribution<double> dist(
    //    2.0,
    //    1.0
    //);  
    //double valor = dist(gen);
    //if(valor > (double)LLONG_MAX)
    //    valor = (double)LLONG_MAX;  
    //return (uint64_t)valor;

    //para normal
    //normal_distribution<double> dist(
    //    (double)LLONG_MAX / 2.0,
    //    (double)LLONG_MAX / 4.0
    //);
    //double valor = dist(gen);
    //return (uint64_t)valor;
    //return generarUint64Normal();
    return generarUint64NormalAlta();
}

template<size_t Bytes>
BigUInt<Bytes> generarBigUIntNormalAlta()
{
    BigUInt<Bytes> value;

    std::normal_distribution<double> dist(
        Bytes *0.8,
        Bytes *0.1
    );

    int bytes_usados =
        (int)dist(gen);

    if(bytes_usados < 1)
        bytes_usados = 1;

    if(bytes_usados > (int)Bytes)
        bytes_usados = Bytes;

    std::uniform_int_distribution<uint16_t>
        byte_dist(0,255);

    for(int i = 0; i < bytes_usados; i++)
    {
        value.data[i] =
            (uint8_t)byte_dist(gen);
    }

    return value;
}

template<size_t Bytes>
BigUInt<Bytes> generarBigUInt()
{
    BigUInt<Bytes> value;

    for(size_t i = 0; i < Bytes; i += 8)
    {
        uint64_t parte = generarUint64();

        memcpy(
            value.data + i,
            &parte,
            min((size_t)8, Bytes - i)
        );
    }

    return value;
}

template<size_t Bytes>
BigUInt<Bytes> generarBigUIntNormal()
{
    BigUInt<Bytes> value;

    normal_distribution<double> dist(
        Bytes / 2.0,
        Bytes / 4.0
    );

    int bytes_usados =
        (int)dist(gen);

    if(bytes_usados < 1)
        bytes_usados = 1;

    if(bytes_usados > (int)Bytes)
        bytes_usados = Bytes;

    uniform_int_distribution<uint16_t>
        byte_dist(0, 255);

    for(int i = 0;
        i < bytes_usados;
        i++)
    {
        value.data[i] =
            (uint8_t)byte_dist(gen);
    }

    return value;
}

template<size_t Bytes>
BigUInt<Bytes> generarBigUIntLogNormal()
{
    BigUInt<Bytes> value;

    lognormal_distribution<double> size_dist(
        1.5,
        1.0
    );

    size_t bytes_usados =
        min(
            (size_t)size_dist(gen) + 1,
            Bytes
        );

    uniform_int_distribution<uint16_t>
        byte_dist(0, 255);

    for(size_t i = 0;
        i < bytes_usados;
        i++)
    {
        value.data[i] =
            (uint8_t)byte_dist(gen);
    }

    return value;
}

template<>
UInt128 generarValor<UInt128>()
{
    return generarBigUIntNormalAlta<16>();
}

template<>
UInt192 generarValor<UInt192>()
{
    return generarBigUIntNormalAlta<24>();
}

template<>
UInt256 generarValor<UInt256>()
{
    return generarBigUIntNormalAlta <32>();
}

// ======================================================
// GENERAR VECTOR
// ======================================================

template<typename T>
vector<T> generarDatos(size_t n)
{
    vector<T> datos;

    datos.reserve(n);

    for(size_t i = 0; i < n; i++)
    {
        datos.push_back(
            generarValor<T>()
        );
    }

    return datos;
}

// ======================================================
// BENCHMARK
// ======================================================

template<typename T, typename Func>
void benchmark(
    ofstream& csv,
    const string& algoritmo,
    const vector<T>& original,
    Func funcion,
    size_t espacio
)
{
    vector<T> datos = original;

    auto inicio =
        chrono::high_resolution_clock::now();

    funcion(datos);

    auto fin =
        chrono::high_resolution_clock::now();

   double tiempo =
    chrono::duration<
        double,
        milli
    >(fin - inicio).count();

    csv
        << datos.size() << ","
        << algoritmo << ","
        << sizeof(T) << ","
        << tiempo << ","
        << espacio
        << "\n";
}

// ======================================================
// EJECUTAR
// ======================================================

template<typename T>
void ejecutarBenchmarks(ofstream& csv)
{
    for(size_t exp = 10;
        exp <= 25;
        exp++)
    {
        size_t n = 1ULL << exp;

        auto datos =
            generarDatos<T>(n);

        // ==========================================
        // std::sort Quicksort Estándar de C++ (Introsort)
        // ==========================================

        benchmark<T>(
            csv,
            "std::sort",
            datos,
            [](auto& v)
            {
                sort(
                    v.begin(),
                    v.end()
                );
            },
            datos.capacity() * sizeof(T)
        );

        // ==========================================
        // pdqsort Quicksort Estado del Arte (PDQSort)
        // ==========================================

        benchmark<T>(
            csv,
            "pdqsort",
            datos,
            [](auto& v)
            {
                boost::sort::pdqsort(
                    v.begin(),
                    v.end()
                );
            },
            datos.capacity() * sizeof(T)
        );

        // ==========================================
        // spreadsort SOLO uint64_t Radix Sort Estado del Arte (Spreadsort)
        // ==========================================

        if constexpr(
            is_same_v<T, uint64_t>
        )
        {
            benchmark<T>(
                csv,
                "spreadsort",
                datos,
                [](auto& v)
                {
                    boost::sort::spreadsort::
                        integer_sort(
                            v.begin(),
                            v.end()
                        );
                },
                datos.capacity() * sizeof(T)
            );
        }

        // ==========================================
        // SuccintArraysqrt
        // ==========================================

        {
            auto inicio =
                chrono::high_resolution_clock::now();

            SuccintArraysqrt<T> sa(
                datos
            );

            auto fin =
                chrono::high_resolution_clock::now();
            //sa.debug_print_partitions();
            //sa.debug_stats();
            double tiempo =
                chrono::duration<
                    double,
                    milli
                >(fin - inicio).count();

            csv
                << datos.size() << ","
                << "SuccintArraysqrt"
                << ","
                << sizeof(T) << ","
                << tiempo << ","
                << sa.size_in_bytes()
                << "\n";
        }
    }
}

// ======================================================
// MAIN
// ======================================================

int main()
{
    ofstream csv(
        "resultados.csv"
    );

    csv
        << "tamano,"
        << "algoritmo,"
        << "bytes,"
        << "tiempo_ms,"
        << "espacio_bytes\n";

    ejecutarBenchmarks<uint64_t>(
        csv
    );

    ejecutarBenchmarks<UInt128>(
        csv
    );

    ejecutarBenchmarks<UInt192>(
        csv
    );

    ejecutarBenchmarks<UInt256>(
        csv
    );

    csv.close();

    return 0;
}