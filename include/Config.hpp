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