#pragma once

#include <type_traits>
#include "Config.hpp"
#include "bigUInts/BigUInt.hpp"

#if SUCCINCT_HAS_BOOST
    #include <boost/multiprecision/cpp_int.hpp>
#endif  

template<typename T>
struct is_biguint : std::false_type {};

template<size_t N>
struct is_biguint<BigUInt<N>> : std::true_type {};

template<typename T>
inline constexpr bool is_biguint_v = is_biguint<T>::value;



#if SUCCINCT_HAS_BOOST
template<typename T>
struct is_boost_uint : std::false_type {};

template<>
struct is_boost_uint<boost::multiprecision::cpp_int>: std::true_type {};

template<>
struct is_boost_uint<boost::multiprecision::uint128_t>: std::true_type {};

template<>
struct is_boost_uint<boost::multiprecision::uint256_t>: std::true_type {};
#else
template<typename T>
struct is_boost_uint : std::false_type {};
#endif 


template<typename T>
struct is_supported_type : std::bool_constant<
    std::is_unsigned_v<T> ||
    is_boost_uint<T>::value ||
    is_biguint_v<T>
> {};

template<typename T>
inline constexpr bool is_supported_type_v =
    is_supported_type<T>::value;


    //futuro soporte para unsigned _BitInt(128) y unsigned _BitInt(256)
/*
#if SUCCINCT_HAS_BITINT128
template<>
struct is_supported_type<unsigned _BitInt(128)> : std::true_type {};
#endif

#if SUCCINCT_HAS_BITINT256
template<>
struct is_supported_type<unsigned _BitInt(256)> : std::true_type {};
#endif*/