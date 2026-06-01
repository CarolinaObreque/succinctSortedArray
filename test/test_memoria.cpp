#include <iostream>
#include <vector>
#include <random>
#include <chrono>
#include <fstream>
#include <string>
#include <climits>
#include <string>
#include <sys/resource.h>
#include <unistd.h>

//#include "../VersionFinal/modificaciones/succintArrayop.hpp"

#include "../include/SuccinctArray.hpp"
using namespace std;

// ======================================================
// MEDIR MEMORIA ACTUAL DEL PROCESO (LINUX)
// ======================================================

size_t obtenerMemoriaKB()
{
    long rss = 0L;

    FILE* fp = fopen("/proc/self/statm", "r");

    if(fp == nullptr)
        return 0;

    long paginas = 0;

    if(fscanf(fp, "%*s%ld", &paginas) != 1)
    {
        fclose(fp);
        return 0;
    }

    fclose(fp);

    rss = paginas * sysconf(_SC_PAGESIZE);

    return rss / 1024;
}

// ======================================================
// DISTRIBUCIÓN UNIFORME
// ======================================================

vector<long long int> generarDistribucionLineal(size_t cantidad)
{
    vector<long long int> datos;
    datos.reserve(cantidad);

    random_device rd;
    mt19937 gen(rd());

    uniform_int_distribution<long long int> dist(
        0,
        LLONG_MAX
    );

    for(size_t i = 0; i < cantidad; i++)
    {
        datos.push_back(dist(gen));
    }

    return datos;
}

// ======================================================
// DISTRIBUCIÓN NORMAL
// ======================================================

vector<long long> generarDistribucionNormal(size_t cantidad)
{
    vector<long long> datos;
    datos.reserve(cantidad);

    random_device rd;
    mt19937_64 gen(rd());

    normal_distribution<long double> dist(
        (long double)LLONG_MAX / 2.0L,
        (long double)LLONG_MAX / 8.0L
    );

    for(size_t i = 0; i < cantidad; i++)
    {
        long double valor = dist(gen);

        // evitar overflow
        if(valor < 0)
            valor = 0;

        if(valor > LLONG_MAX)
            valor = LLONG_MAX;

        datos.push_back((long long)valor);
    }

    return datos;
}

// Distribucion Log-Normal
vector<long long> generarDistribucionLogNormal(size_t cantidad)
{
    vector<long long> datos;
    datos.reserve(cantidad);

    random_device rd;
    mt19937_64 gen(rd());

    // media logarítmica y desviación
    lognormal_distribution<double> dist(
        10.0,
        100.0
    );

    for(size_t i = 0; i < cantidad; i++)
    {
        double valor = dist(gen);

        // limitar al rango de long long
        if(valor > (double)LLONG_MAX)
            valor = (double)LLONG_MAX;

        datos.push_back((long long)valor);
    }

    return datos;
}



// Distribucion geometrica 

vector<long long> generarDistribucionGeometrica(size_t cantidad)
{
    vector<long long> datos;
    datos.reserve(cantidad);

    random_device rd;
    mt19937_64 gen(rd());

    // p = probabilidad de éxito
    // menor p -> números más grandes
    geometric_distribution<long long> dist(
        0.00000000000001 // p muy pequeño para generar números grandes
    );

    for(size_t i = 0; i < cantidad; i++)
    {
        datos.push_back(dist(gen));
    }

    return datos;
}
// ======================================================
// MAIN
// ======================================================

int main()
{
    // --------------------------------------------------
    // EJEMPLO:
    // 1 GB EN INTS
    // --------------------------------------------------

    size_t cantidadInts = 1000000; 

    cout << "Cantidad de enteros: "
         << cantidadInts << endl;

    // ==================================================
    // MEMORIA INICIAL
    // ==================================================

    size_t memoriaInicial =
        obtenerMemoriaKB();

    cout << "Memoria inicial: "
         << memoriaInicial
         << " KB" << endl;

    // ==================================================
    // GENERAR VECTOR BASE
    // ==================================================

    auto inicioVector =
        chrono::high_resolution_clock::now();

    vector<long long int> datos =
        generarDistribucionGeometrica(cantidadInts);

    auto finVector =
        chrono::high_resolution_clock::now();

    size_t memoriaVector =
        obtenerMemoriaKB();

    // ==================================================
    // TU ESTRUCTURA COMPRIMIDA
    // ==================================================

    auto inicioCompresion =
        chrono::high_resolution_clock::now();

    /*
        EJEMPLO:

        MiEstructura estructura;

        for(const auto& x : datos)
        {
            estructura.insertar(x);
        }
    */
   SuccinctArray<long long int> sa(datos);

    auto finCompresion =
        chrono::high_resolution_clock::now();

    size_t memoriaFinal =
        obtenerMemoriaKB();
    //insertamos
    //datos.push_back(1);
    //sa.insert(1);
    //datos.push_back(LLONG_MAX);
    //sa.insert(LLONG_MAX);
    //borramos  el número "1" si es que existe
    //datos.erase(std::remove(datos.begin(), datos.end(), 1), datos.end());
    //sa.erase(1);
    //sa.debug_print_partitions();
   
    sa.debug_print_partitions();

    //SuccintArraysqrt<long int> sa2(sa);
   
   
    // ==================================================
    // RESULTADOS
    // ==================================================

    chrono::duration<double> tiempoVector =
        finVector - inicioVector;

    chrono::duration<double> tiempoCompresion =
        finCompresion - inicioCompresion;

    cout << endl;
    cout << "========== RESULTADOS ==========" << endl;

    cout << "Tiempo generar vector: "
         << tiempoVector.count()
         << " s" << endl;

    cout << "Memoria despues vector: "
         << memoriaVector
         << " KB" << endl;

    cout << endl;

    cout << "Tiempo estructura comprimida: "
         << tiempoCompresion.count()
         << " s" << endl;

    cout << "Memoria final total: "
         << memoriaFinal
         << " KB" << endl;

    cout << endl;

    cout << "Memoria usada por estructura: "
         << (memoriaFinal - memoriaVector)
         << " KB" << endl;
    
    size_t raw_size = datos.capacity() * sizeof(long long int); 
    size_t compressed_size = sa.size_in_bytes();
    size_t tamano = sa.size();

    std::cout << "Número de elementos en SuccintArray: " << tamano << "\n";
    std::cout << "Original Size: " << raw_size << " bytes\n";
    std::cout << "Succint  Size: " << compressed_size << " bytes\n";
    std::cout << "Ratio: " << (double)compressed_size / raw_size * 100.0 << "%\n";

    sa.debug_stats();
    cout << "================================" << endl;

    vector<long long int> datos2 = {};
    std::cout << "tamaño del vector de ints: " << datos2.size() << "\n";
    std::cout << "tamaño del vector de ints en bytes: " << datos2.capacity() * sizeof(long long int) << " bytes\n";
    SuccinctArray<long long int> sa2(datos2);
    sa2.debug_stats();
    sa2.insert(42);
    sa2.debug_stats();
    sa2.insert(100);
    sa2.insert(200);
    sa2.insert(20);
    sa2.debug_stats();

    return 0;
}