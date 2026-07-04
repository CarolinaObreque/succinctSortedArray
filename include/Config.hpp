#pragma once

#if defined(__SIZEOF_INT128__)
    #define SUCCINCT_HAS_UINT128 1
#else
    #define SUCCINCT_HAS_UINT128 0
#endif

#if __has_include(<boost/multiprecision/cpp_int.hpp>)
    #define SUCCINCT_HAS_BOOST 1
#else
    #define SUCCINCT_HAS_BOOST 0
#endif

#if defined(__BITINT_MAXWIDTH__)
    #if __BITINT_MAXWIDTH__ >= 128
        #define SUCCINCT_HAS_BITINT128 1
    #else
        #define SUCCINCT_HAS_BITINT128 0
    #endif
    #if __BITINT_MAXWIDTH__ >= 256
        #define SUCCINCT_HAS_BITINT256 1
    #else
        #define SUCCINCT_HAS_BITINT256 0
    #endif
#else
    #define SUCCINCT_HAS_BITINT128 0
    #define SUCCINCT_HAS_BITINT256 0
#endif