#pragma once

#include <cassert>
#include <cstdint>
#include <type_traits>

namespace PlainEngine
{
    template <typename E>
    class Flag32
    {
        static_assert(std::is_enum_v<E>, "An enum type is required");
        static_assert(
            sizeof(std::underlying_type_t<E>) <= sizeof(uint32_t),
            "The enum type is too large");

    public:
        constexpr Flag32() = default;

        constexpr explicit Flag32(uint32_t rawData)
            : _data(rawData)
        {
        }

        template <typename... Values>
        constexpr explicit Flag32(E first, Values... remaining)
        {
            add(first, remaining...);
        }

        constexpr bool get(E value) const
        {
            return (_data & static_cast<uint32_t>(value)) != 0;
        }

        constexpr bool operator[](E value) const
        {
            return get(value);
        }

        constexpr void add(E value)
        {
            _data |= static_cast<uint32_t>(value);
        }

        template <typename... Values>
        constexpr void add(E first, Values... remaining)
        {
            add(first);
            (add(remaining), ...);
        }

        constexpr Flag32 operator|(Flag32 other) const
        {
            return Flag32{_data | other._data};
        }

        constexpr void remove(E value)
        {
            _data &= ~static_cast<uint32_t>(value);
        }

        static constexpr Flag32 Remove(Flag32 flags, E value)
        {
            flags.remove(value);
            return flags;
        }

        constexpr void reset()
        {
            _data = 0;
        }

        constexpr uint32_t getRawData() const
        {
            return _data;
        }

    private:
        uint32_t _data = 0;
    };

}

template <typename E>
    requires std::is_enum_v<E>
constexpr PlainEngine::Flag32<E> operator|(E left, E right)
{
    return PlainEngine::Flag32<E>{left, right};
}
