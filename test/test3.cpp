#include <iostream>
#include <vector>
#include <string>

#include <boost/multiprecision/cpp_int.hpp>

std::ostream& operator<<(std::ostream& os, __uint128_t v)
{
    if (v == 0)
        return os << '0';

    std::string s;

    while (v > 0)
    {
        s.push_back('0' + (v % 10));
        v /= 10;
    }

    std::reverse(s.begin(), s.end());

    return os << s;
}

#include "../include/SuccinctArray.hpp"
#include "../include/bigUInts/BigUInt.hpp"

using boost::multiprecision::cpp_int;
using UInt256 = BigUInt<32>;

template<typename T>
void test_type(const std::string& name,
               const std::vector<T>& data)
{
    std::cout << "\n========================================\n";
    std::cout << "TEST: " << name << "\n";
    std::cout << "========================================\n";

    try
    {
        SuccinctArray<T> sa(data, 0.1);

        std::cout << "[OK] Construccion\n";

        bool found_all = true;

        for(const auto& v : data)
        {
            if(sa.bbsearch(v) == -1)
            {
                found_all = false;
                break;
            }
        }

        std::cout
            << (found_all ?
                "[OK] Busqueda\n" :
                "[FAIL] Busqueda\n");

        if(!data.empty())
        {
            T extra = data.front();

            sa.insert(extra);

            if(sa.bbsearch(extra) != -1)
                std::cout << "[OK] Insert\n";
            else
                std::cout << "[FAIL] Insert\n";

            sa.delete_value(extra);

            std::cout << "[OK] Delete\n";
        }
        T x = sa.lookup(4); // Solo para verificar que no lanza excepción
        std::cout
            << "Lookup(4): " << x << "\n";
        sa.delete_at(4); // Solo para verificar que no lanza excepción
        std::cout
            << "Size(bytes): "
            << sa.size_in_items()
            << "\n";

        std::cout
            << "Items: "
            << sa.size()
            << "\n";

        sa.debug_print();
        
       
    }
    catch(const std::exception& e)
    {
        std::cout
            << "[EXCEPTION] "
            << e.what()
            << "\n";
    }
    catch(...)
    {
        std::cout
            << "[EXCEPTION] desconocida\n";
    }
}

int main()
{
    std::cout << "========================================\n";
    std::cout << "PRUEBAS DE TIPOS PARA SUCCINCTARRAY\n";
    std::cout << "========================================\n";

    static_assert(std::is_unsigned_v<uint8_t>);
    static_assert(std::is_unsigned_v<uint16_t>);
    static_assert(std::is_unsigned_v<uint32_t>);
    static_assert(std::is_unsigned_v<uint64_t>);

    // ------------------------------------
    // uint8_t
    // ------------------------------------

    test_type<uint8_t>(
        "uint8_t",
        {
            10,
            100,
            0,
            1,
            255
        }
    );

    // ------------------------------------
    // uint16_t
    // ------------------------------------

    test_type<uint16_t>(
        "uint16_t",
        {
            255,
            256,
            0,
            1,
            65535
        }
    );

    // ------------------------------------
    // uint32_t
    // ------------------------------------

    test_type<uint32_t>(
        "uint32_t",
        {   255u,
            65535u,
            0u,
            1u,
            4294967295u
        }
    );

    // ------------------------------------
    // uint64_t
    // ------------------------------------

    test_type<uint64_t>(
        "uint64_t",
        {   1ULL,
            255ULL,
            0ULL,
            65535ULL,
            18446744073709551615ULL
        }
    );

#ifdef __SIZEOF_INT128__

    static_assert(std::is_unsigned_v<__uint128_t>);

    // ------------------------------------
    // __uint128_t
    // ------------------------------------

    using u128 = __uint128_t;

    std::vector<u128> v128;

    v128.push_back(255);
    v128.push_back(u128(1) << 64);
    v128.push_back(0);
    v128.push_back(1);
    v128.push_back(u128(1) << 100);

    test_type<u128>(
        "__uint128_t",
        v128
    );

#endif

    // ------------------------------------
    // boost::multiprecision::cpp_int
    // ------------------------------------

    {
        std::vector<cpp_int> data;
        data.emplace_back(255);
        data.emplace_back(cpp_int(1) << 100);
        data.emplace_back(0);
        data.emplace_back(1);
        data.emplace_back(cpp_int(1) << 200);

        test_type<cpp_int>(
            "boost::multiprecision::cpp_int",
            data
        );
    }

    // ------------------------------------
    // BigUInt<32>
    // ------------------------------------

    {
        std::vector<UInt256> data;

        UInt256 a(0);
        UInt256 b(1);
        UInt256 c(255);
        UInt256 d(65535);

        UInt256 e;

        for(size_t i = 0; i < 32; ++i)
            e.data[i] = 0xFF;

        data.push_back(a);
        data.push_back(b);
        data.push_back(c);
        data.push_back(d);
        data.push_back(e);

        test_type<UInt256>(
            "BigUInt<32>",
            data
        );

    }

    /*char
bool
int32_t
boost::multiprecision::uint256_t
std::array<uint8_t,32>*/
    /*{ // char
        std::vector<char> data = {
            0,
            1,
            10,
            100,
            127
        };

        test_type<char>(
            "char",
            data
        );
    }

    { // bool
        std::vector<bool> data = {
            false,
            true
        };

        test_type<bool>(
            "bool",
            data
        );
    }

    { // int32_t
        std::vector<int32_t> data = {
            -1,
            0,
            1,
            10,
            100,
            2147483647
        };

        test_type<int32_t>(
            "int32_t",
            data
        );
    }
*/
    { // boost::multiprecision::uint256_t
        using uint256 = boost::multiprecision::uint256_t;

        std::vector<uint256> data = {
            uint256(0),
            uint256(1),
            uint256(10),
            uint256(100),
            (uint256(1) << 200) - 1
        };

        test_type<uint256>(
            "boost::multiprecision::uint256_t",
            data
        );
    }

    //prueba de bitint128 y bitint256
    #if SUCCINCT_HAS_BITINT128
    { // unsigned _BitInt(128)

        std::vector<unsigned _BitInt(128)> data = {
            unsigned _BitInt(128)(0),
            unsigned _BitInt(128)(1),
            unsigned _BitInt(128)(10),
            unsigned _BitInt(128)(100),
            (unsigned _BitInt(128)(1) << 100) - 1
        };

        test_type<unsigned _BitInt(128)>(
            "unsigned _BitInt(128)",
            data
        );
    }
    #endif

    #if SUCCINCT_HAS_BITINT256
    { // unsigned _BitInt(256)

        std::vector<unsigned _BitInt(256)> data = {
            unsigned _BitInt(256)(0),
            unsigned _BitInt(256)(1),
            unsigned _BitInt(256)(10),
            unsigned _BitInt(256)(100),
            (unsigned _BitInt(256)(1) << 200) - 1
        };

        test_type<unsigned _BitInt(256)>(
            "unsigned _BitInt(256)",
            data
        );
    }
    #endif


    /*{ // std::array<uint8_t,32>
        using arr32 = std::array<uint8_t,32>;

        std::vector<arr32> data;

        arr32 a{};
        arr32 b{};
        arr32 c{};

        a[0] = 0;
        b[0] = 1;
        c[0] = 255;

        for(size_t i = 0; i < 32; ++i)
            c[i] = 0xFF;

        data.push_back(a);
        data.push_back(b);
        data.push_back(c);

        test_type<arr32>(
            "std::array<uint8_t,32>",
             data
         );
    }
*/
    return 0;
}