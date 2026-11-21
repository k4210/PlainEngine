#pragma once

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <optional>
#include <utility>

namespace PlainEngine
{
    template <typename T, uint32_t kMinInlineCapacity = 1>
    class VectorSBO
    {
    public:
        static constexpr uint32_t kInlineCapacity = std::max(
            static_cast<uint32_t>(sizeof(T*) / sizeof(T)),
            kMinInlineCapacity);
        static_assert(kInlineCapacity >= 1);

        using iterator = T*;
        using const_iterator = const T*;

        VectorSBO() = default;
        VectorSBO(const VectorSBO&) = delete;
        VectorSBO& operator=(const VectorSBO&) = delete;

        VectorSBO(VectorSBO&& other)
            : VectorSBO()
        {
            *this = std::move(other);
        }

        VectorSBO& operator=(VectorSBO&& other)
        {
            if (this == &other)
                return *this;

            reset();
            if (!isInline())
            {
                deallocate(_storage.allocation);
                std::construct_at(&_storage.inlineStorage);
                _allocationSize = 0;
            }

            if (!other.isInline())
            {
                std::construct_at(&_storage.allocation, other._storage.allocation);
                _size = other._size;
                _allocationSize = other._allocationSize;

                std::construct_at(&other._storage.inlineStorage);
                other._size = 0;
                other._allocationSize = 0;
            }
            else
            {
                for (std::size_t index = 0; index < other._size; ++index)
                {
                    std::construct_at(
                        getData() + index, std::move(other.getData()[index]));
                    ++_size;
                }
                other.reset();
            }

            return *this;
        }

        ~VectorSBO()
        {
            reset();
            if (!isInline())
            {
                deallocate(_storage.allocation);
            }
        }

        const T& operator[](std::size_t position) const
        {
            assert(position < _size);
            return getData()[position];
        }

        T& operator[](std::size_t position)
        {
            assert(position < _size);
            return getData()[position];
        }

        const_iterator begin() const
        {
            return getData();
        }

        iterator begin()
        {
            return getData();
        }

        const_iterator end() const
        {
            return getData() + _size;
        }

        iterator end()
        {
            return getData() + _size;
        }

        std::size_t size() const
        {
            return _size;
        }

        std::size_t capacity() const
        {
            return isInline() ? kInlineCapacity : _allocationSize;
        }

        template <typename... Args>
        T& emplace_back(Args&&... args)
        {
            ensureCapacityForOne();
            std::construct_at(getData() + _size, std::forward<Args>(args)...);
            ++_size;
            return getData()[_size - 1];
        }

        T& add(T&& element)
        {
            return emplace_back(std::move(element));
        }

        void shrink(uint32_t slack = 0)
        {
            const std::size_t newCapacity =
                static_cast<std::size_t>(_size) + slack;
            if (newCapacity < capacity())
            {
                resizeAllocation(static_cast<uint32_t>(newCapacity));
            }
        }

        void reset()
        {
            for (std::size_t index = 0; index < _size; ++index)
            {
                std::destroy_at(getData() + index);
            }
            _size = 0;
        }

        void reserve(uint32_t newCapacity)
        {
            if (newCapacity > capacity())
            {
                resizeAllocation(newCapacity);
            }
        }

        std::size_t iterator_to_index(T* item) const
        {
            assert(item >= begin() && item <= end());
            return static_cast<std::size_t>(item - begin());
        }

        void remove(std::size_t index, bool swapWithLast)
        {
            assert(index < _size);
            const std::size_t lastIndex = _size - 1;
            if (index != lastIndex)
            {
                if (swapWithLast)
                {
                    getData()[index] = std::move(getData()[lastIndex]);
                }
                else
                {
                    std::move(
                        getData() + index + 1,
                        getData() + _size,
                        getData() + index);
                }
            }

            std::destroy_at(getData() + lastIndex);
            --_size;
        }

        std::optional<T> pop()
        {
            if (_size == 0)
                return std::nullopt;

            std::optional<T> result{std::move(getData()[_size - 1])};
            std::destroy_at(getData() + _size - 1);
            --_size;
            return result;
        }

    private:
        struct InlineStorage
        {
            alignas(T) std::byte bytes[sizeof(T) * kInlineCapacity];
        };

        union Storage
        {
            InlineStorage inlineStorage;
            T* allocation;

            constexpr Storage()
                : inlineStorage{}
            {
            }

            ~Storage() {}
        };

        bool isInline() const
        {
            return _allocationSize == 0;
        }

        static T* allocate(std::size_t capacity)
        {
            return static_cast<T*>(::operator new(
                capacity * sizeof(T), std::align_val_t{alignof(T)}));
        }

        static void deallocate(T* data)
        {
            ::operator delete(data, std::align_val_t{alignof(T)});
        }

        T* getData()
        {
            return isInline()
                ? reinterpret_cast<T*>(_storage.inlineStorage.bytes)
                : _storage.allocation;
        }

        const T* getData() const
        {
            return isInline()
                ? reinterpret_cast<const T*>(_storage.inlineStorage.bytes)
                : _storage.allocation;
        }

        void ensureCapacityForOne()
        {
            if (_size == capacity())
            {
                const uint32_t currentCapacity =
                    static_cast<uint32_t>(capacity());
                resizeAllocation(std::max<uint32_t>(
                    2 * currentCapacity, 16));
            }
        }

        void resizeAllocation(uint32_t newCapacity)
        {
            assert(newCapacity >= _size);
            const bool oldIsInline = isInline();
            const bool newIsInline = newCapacity <= kInlineCapacity;
            if (oldIsInline && newIsInline)
                return;
            if (!oldIsInline && !newIsInline && newCapacity == _allocationSize)
                return;

            T* const oldData = getData();
            T* newData;
            if (newIsInline)
            {
                std::construct_at(&_storage.inlineStorage);
                newData = reinterpret_cast<T*>(_storage.inlineStorage.bytes);
            }
            else
            {
                newData = allocate(newCapacity);
            }

            for (std::size_t index = 0; index < _size; ++index)
            {
                std::construct_at(newData + index, std::move(oldData[index]));
                std::destroy_at(oldData + index);
            }

            if (!oldIsInline)
            {
                deallocate(oldData);
            }

            if (newIsInline)
            {
                _allocationSize = 0;
            }
            else
            {
                if (oldIsInline)
                {
                    std::construct_at(&_storage.allocation, newData);
                }
                else
                {
                    _storage.allocation = newData;
                }
                _allocationSize = newCapacity;
            }
        }

        Storage _storage;
        uint32_t _size = 0;
        uint32_t _allocationSize = 0;
    };
}
