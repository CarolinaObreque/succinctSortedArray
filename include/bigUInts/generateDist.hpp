#pragma once

#include <random>
#include <limits>
#include <cstdint>
#include <cstring>
#include <algorithm>

#include "BigUInt.hpp"

// ======================================================
// ALIASES
// ======================================================

using UInt128 = BigUInt<16>;
using UInt192 = BigUInt<24>;
using U256 = BigUInt<32>;

// ======================================================
// RNG GLOBAL
// ======================================================

inline std::random_device rd;
inline std::mt19937_64 gen(rd());

// ======================================================
// ENUM DISTRIBUCIONES
// ======================================================

enum class Distribucion
{
    Uniforme,
    Normal,
    NormalAlta,
    LogNormal
};

// ======================================================
// UINT64 GENERATORS
// ======================================================

inline uint64_t generarUint64Uniforme()
{
    std::uniform_int_distribution<uint64_t> dist(
        0,
        std::numeric_limits<uint64_t>::max()
    );

    return dist(gen);
}


inline uint64_t generarUint64NormalAlta()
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

inline uint64_t generarUint64Normal()
{
    uint64_t value = 0;

    std::normal_distribution<double> dist(
        4.0,
        2.0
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

inline uint64_t generarUint64LogNormal()
{
    uint64_t value = 0;

    std::lognormal_distribution<double> dist(
        1.5,
        1.0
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

// ======================================================
// BIGUINT GENERATORS
// ======================================================

template<size_t Bytes>
BigUInt<Bytes> generarBigUIntUniforme()
{
    BigUInt<Bytes> value;

    for(size_t i = 0; i < Bytes; i += 8)
    {
        uint64_t parte =
            generarUint64Uniforme();

        memcpy(
            value.data + i,
            &parte,
            std::min(
                (size_t)8,
                Bytes - i
            )
        );
    }

    return value;
}



template<size_t Bytes>
BigUInt<Bytes> generarBigUIntNormal()
{
    BigUInt<Bytes> value;

    std::normal_distribution<double> dist(
        Bytes / 2.0,
        Bytes / 4.0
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
BigUInt<Bytes> generarBigUIntLogNormal()
{
    BigUInt<Bytes> value;

    std::lognormal_distribution<double> dist(
        1.5,
        1.0
    );

    size_t bytes_usados =
        std::min(
            (size_t)dist(gen) + 1,
            Bytes
        );

    std::uniform_int_distribution<uint16_t>
        byte_dist(0,255);

    for(size_t i = 0; i < bytes_usados; i++)
    {
        value.data[i] =
            (uint8_t)byte_dist(gen);
    }

    return value;
}

// ======================================================
// GENERADOR GENERICO
// ======================================================

template<typename T>
T generarValor(
    Distribucion d
);

// ======================================================
// UINT64 SPECIALIZATION
// ======================================================

template<>
inline uint64_t generarValor<uint64_t>(
    Distribucion d
)
{
    switch(d)
    {
        case Distribucion::Uniforme:
            return generarUint64Uniforme();

        case Distribucion::Normal:
            return generarUint64Normal();

        case Distribucion::NormalAlta:
            return generarUint64NormalAlta();

        case Distribucion::LogNormal:
            return generarUint64LogNormal();
    }

    return 0;
}

// ======================================================
// BIGUINT SPECIALIZATION
// ======================================================

template<size_t Bytes>
BigUInt<Bytes> generarBigUInt(
    Distribucion d
)
{
    switch(d)
    {
        case Distribucion::Uniforme:
            return generarBigUIntUniforme<Bytes>();

        case Distribucion::Normal:
            return generarBigUIntNormal<Bytes>();

        case Distribucion::NormalAlta:
            return generarBigUIntNormalAlta<Bytes>();

        case Distribucion::LogNormal:
            return generarBigUIntLogNormal<Bytes>();
    }

    return BigUInt<Bytes>();
}

template<>
inline UInt128 generarValor<UInt128>(
    Distribucion d
)
{
    return generarBigUInt<16>(d);
}

template<>
inline UInt192 generarValor<UInt192>(
    Distribucion d
)
{
    return generarBigUInt<24>(d);
}

template<>
inline U256 generarValor<U256>(
    Distribucion d
)
{
    //return generarBigUInt<32>(d);
    return generarBigUInt<32>(d);
}


// ======================================================
// GENERAR VECTOR
// ======================================================

template<typename T>
std::vector<T> generarDatos(
    size_t n,
    Distribucion d
)
{
    std::vector<T> datos;

    datos.reserve(n);

    for(size_t i = 0; i < n; i++)
    {
        datos.push_back(
            generarValor<T>(d)
        );
    }

    return datos;
}