#pragma once

#include <string>
#include <cstddef>

namespace skc
{
    template <typename T, std::size_t N, std::size_t K>
    class skCrypter
    {
    public:
        constexpr skCrypter(const T* data)
        {
            for (std::size_t i = 0; i < N; ++i)
                _data[i] = static_cast<T>(data[i] ^ (K + i));
        }

        const T* decrypt()
        {
            for (std::size_t i = 0; i < N; ++i)
                _data[i] = static_cast<T>(_data[i] ^ (K + i));
            return _data;
        }

        void clear()
        {
            for (std::size_t i = 0; i < N; ++i)
                _data[i] = 0;
        }

    private:
        T _data[N]{};
    };
}

#define skCrypt(str) skc::skCrypter<char, sizeof(str), __TIME__[4] * 19 + __TIME__[6] * 37 + __LINE__>(str)
