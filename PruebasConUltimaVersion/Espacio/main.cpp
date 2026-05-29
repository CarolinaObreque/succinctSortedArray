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
#include <sdsl/enc_vector.hpp>
#include <sdsl/util.hpp>

#include "../Ordenamiento/include/generateDist.hpp"

#include "../../VersionFinal/modificaciones/succintArrayop.hpp"

using namespace std;

// ======================================================
// RNG
// ======================================================
// ======================================================
// STRING DISTRIBUCION
// ======================================================



string nombreDistribucion(
    Distribucion d
)
{
    switch(d)
    {
        case Distribucion::Uniforme:
            return "uniforme";

        case Distribucion::Normal:
            return "normal";

        case Distribucion::NormalAlta:
            return "normal_alta";

        case Distribucion::LogNormal:
            return "lognormal";
    }

    return "desconocida";
}

// ======================================================
// GENERAR DATOS
// ======================================================

vector<uint64_t> generarDatos(
    size_t n,
    Distribucion d
)
{
    vector<uint64_t> datos;

    datos.reserve(n);

    for(size_t i = 0; i < n; i++)
    {
        datos.push_back(
            generarValor<uint64_t>(d)
        );
    }

    return datos;
}


// ======================================================
// VECTOR NORMAL
// ======================================================

void benchmarkVector(
    ofstream& csv,
    const vector<uint64_t>& datos,
    const string& distribucion
)
{
    size_t espacio =
        datos.size() *
        sizeof(uint64_t);

    double bits =
        (double)(espacio * 8)
        / datos.size();

    csv
        << datos.size() << ","
        << distribucion << ","
        << "vector" << ","
        << espacio << ","
        << espacio << ","
        << bits << "\n";
}

// ======================================================
// SUCCINT ARRAY
// ======================================================

void benchmarkSuccint(
    ofstream& csv,
    const vector<uint64_t>& original,
    const string& distribucion
)
{
    vector<uint64_t> datos =
        original;

    //sort(
    //    datos.begin(),
    //    datos.end()
    //);

    //datos.erase(
    //    unique(
    //        datos.begin(),
    //        datos.end()
    //    ),
    //    datos.end()
    // );

    auto inicio =
        chrono::high_resolution_clock::now();

    SuccintArraysqrt<uint64_t>
        sa(datos,0);

    auto fin =
        chrono::high_resolution_clock::now();

    double tiempo =
        chrono::duration<
            double,
            milli
        >(fin - inicio).count();
    //sa.debug_stats();

    size_t espacio =
        sa.size_in_bytes();

    double bits =
        (double)(espacio * 8)
        / sa.size();

    csv
        << sa.size() << ","
        << distribucion << ","
        << "succint_array" << ","
        << tiempo << ","
        << espacio << ","
        << bits << "\n";
}

// ======================================================
// ELIAS FANO FOLLY
// ======================================================

//void benchmarkEliasFano(
//    ofstream& csv,
//    const vector<uint64_t>& original,
//    const string& distribucion
//)
//{
//    vector<uint64_t> datos =
//        original;

  //  sort(
  //      datos.begin(),
   //     datos.end()
   // );

//    datos.erase(
//        unique(
//            datos.begin(),
//            datos.end()
//        ),
//        datos.end()
//    );

//    auto inicio =
//        chrono::high_resolution_clock::now();

//    using EF =
//        folly::compression::
//        EliasFanoEncoder<uint64_t>;

//    auto compressed =
//        EF::encode(
//            datos.begin(),
//            datos.end()
//        );

//    auto fin =
//        chrono::high_resolution_clock::now();

//    double tiempo =
//        chrono::duration<
//            double,
//            milli
//        >(fin - inicio).count();

//    size_t espacio =
//        compressed.data.size();

//    double bits =
//        (double)(espacio * 8)
//        / datos.size();

//    csv
//        << datos.size() << ","
//        << distribucion << ","
//        << "elias_fano_folly" << ","
//        << tiempo << ","
//        << espacio << ","
//        << bits << "\n";

//    compressed.free();
//}

// ======================================================
// BENCHMARK SDSl
// ======================================================

void benchmarkSDSL(
    ofstream& csv,
    const vector<uint64_t>& original,
    const string& distribucion
)
{
    vector<uint64_t> datos =
        original;

    sort(
        datos.begin(),
        datos.end()
    );

    datos.erase(
        unique(
            datos.begin(),
            datos.end()
        ),
        datos.end()
    );

    auto inicio =
        chrono::high_resolution_clock::now();

    sdsl::enc_vector<> ev(
        datos
    );

    auto fin =
        chrono::high_resolution_clock::now();

    double tiempo =
        chrono::duration<
            double,
            milli
        >(fin - inicio).count();

    size_t espacio =
        sdsl::size_in_bytes(ev);

    double bits =
        (double)(espacio * 8)
        / datos.size();

    csv
        << datos.size() << ","
        << distribucion << ","
        << "sdsl_enc_vector" << ","
        << tiempo << ","
        << espacio << ","
        << bits << "\n";
}

// ======================================================
// EJECUTAR
// ======================================================

void ejecutarDistribucion(
    ofstream& csv,
    Distribucion dist
)
{
    string nombre =
        nombreDistribucion(dist);

    for(size_t exp = 10;
        exp <= 30;
        exp++)
    {
        size_t n =
            1ULL << exp;

        cout
            << "Distribucion: "
            << nombre
            << "  n="
            << n
            << endl;

        auto datos =
            generarDatos(
                n,
                dist
            );

        benchmarkVector(
            csv,
            datos,
            nombre
        );

        benchmarkSuccint(
            csv,
            datos,
            nombre
        );

        //benchmarkSDSL(
        //    csv,
        //    datos,
        //    nombre
        //);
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
        << "n,"
        << "distribucion,"
        << "estructura,"
        << "tiempo_ms,"
        << "espacio_bytes,"
        << "bits_por_elemento\n";

    ejecutarDistribucion(
        csv,
        Distribucion::Uniforme
    );

    ejecutarDistribucion(
        csv,
        Distribucion::Normal
    );

    ejecutarDistribucion(
        csv,
        Distribucion::NormalAlta
    );

    ejecutarDistribucion(
        csv,
        Distribucion::LogNormal
    );

    csv.close();

    return 0;
}