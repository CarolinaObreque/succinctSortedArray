#pragma once
#include <algorithm>
#include <iomanip>
template<size_t Bytes>
struct BigUInt
{
    uint8_t data[Bytes];

    BigUInt()
    {
        memset(data, 0, Bytes);
        
    }
    BigUInt(uint64_t v)
    {
        memset(data, 0, Bytes);

        memcpy(
            data,
            &v,
            std::min(sizeof(v), Bytes)
        );
    }

     bool operator<(const BigUInt& other) const
    {
        for(int i = Bytes - 1; i >= 0; --i)
        {
            if(data[i] < other.data[i])
                return true;

            if(data[i] > other.data[i])
                return false;
        }

        return false;
    }

    bool operator>(const BigUInt& other) const
    {
        return other < *this;
    }

    bool operator<=(const BigUInt& other) const
    {
        return !(*this > other);
    }

    bool operator>=(const BigUInt& other) const
    {
        return !(*this < other);
    }

    bool operator==(const BigUInt& other) const
    {
        return memcmp(data, other.data, Bytes) == 0;
    }

    bool operator!=(const BigUInt& other) const
    {
        return !(*this == other);
    }



};
template<size_t Bytes>
std::ostream& operator<<(std::ostream& os,
                         const BigUInt<Bytes>& val)
{
    os << "0x";

    for(int i = static_cast<int>(Bytes) - 1; i >= 0; --i)
    {
        os << std::hex
           << std::setw(2)
           << std::setfill('0')
           << static_cast<unsigned>(val.data[i]);
    }

    os << std::dec;

    return os;
}
