#pragma once

#include <cstddef>
#include <functional>

namespace PlainEngine
{
    template <typename T>
    std::size_t hash_combine(const std::size_t seed, const T& value)
    {
        return seed ^ (std::hash<T>{}(value) + 0x9e3779b9 + (seed << 6) + (seed >> 2));
    }
}
