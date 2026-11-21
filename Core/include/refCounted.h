#pragma once

#include <atomic>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <utility>

namespace PlainEngine
{
    template <typename DerivedType>
    class RefCounted
    {
    public:
        RefCounted() = default;
        RefCounted(const RefCounted&) = delete;
        RefCounted(RefCounted&&) = delete;
        RefCounted& operator=(const RefCounted&) = delete;
        RefCounted& operator=(RefCounted&&) = delete;

        ~RefCounted()
        {
            assert(getRefCount() == 0);
        }

        uint32_t addRef() const
        {
            uint32_t refCount = _refCount.load(std::memory_order_relaxed);
            while (true)
            {
                assert(refCount < std::numeric_limits<uint32_t>::max());
                if (refCount == std::numeric_limits<uint32_t>::max())
                    return refCount;

                if (_refCount.compare_exchange_weak(
                        refCount,
                        refCount + 1,
                        std::memory_order_relaxed,
                        std::memory_order_relaxed))
                    return refCount + 1;
            }
        }

        void release() const
        {
            uint32_t refCount = _refCount.load(std::memory_order_relaxed);
            while (true)
            {
                assert(refCount > 0);
                if (refCount == 0)
                    return;

                if (_refCount.compare_exchange_weak(
                        refCount,
                        refCount - 1,
                        std::memory_order_acq_rel,
                        std::memory_order_relaxed))
                    break;
            }

            if (refCount == 1)
            {
                auto* const derived = static_cast<DerivedType*>(
                    const_cast<RefCounted*>(this));
                if constexpr (requires { derived->onRefCountZero(); })
                {
                    derived->onRefCountZero();
                }
                else
                {
                    delete derived;
                }
            }
        }

        uint32_t getRefCount() const
        {
            return _refCount.load(std::memory_order_relaxed);
        }

    private:
        mutable std::atomic<uint32_t> _refCount = 0;
    };

    template <typename ReferencedType>
    class RefCountPtr
    {
    public:
        RefCountPtr() = default;

        RefCountPtr(ReferencedType* reference, bool addRef = true)
            : _reference(reference)
        {
            if (_reference && addRef)
            {
                _reference->addRef();
            }
            assert(!_reference || _reference->getRefCount() > 0);
        }

        RefCountPtr(ReferencedType& reference)
            : RefCountPtr(&reference)
        {
        }

        RefCountPtr(const RefCountPtr& other)
            : RefCountPtr(other.get())
        {
        }

        RefCountPtr(RefCountPtr&& other)
            : _reference(std::exchange(other._reference, nullptr))
        {
        }

        RefCountPtr& operator=(ReferencedType* reference)
        {
            if (_reference == reference)
                return *this;

            if (reference)
            {
                reference->addRef();
            }
            if (_reference)
            {
                _reference->release();
            }
            _reference = reference;
            return *this;
        }

        RefCountPtr& operator=(const RefCountPtr& other)
        {
            return *this = other.get();
        }

        RefCountPtr& operator=(RefCountPtr&& other)
        {
            if (this == &other)
                return *this;

            ReferencedType* const oldReference = _reference;
            _reference = std::exchange(other._reference, nullptr);
            if (oldReference)
            {
                oldReference->release();
            }
            return *this;
        }

        ~RefCountPtr()
        {
            if (_reference)
            {
                _reference->release();
            }
        }

        template <typename OtherType>
        RefCountPtr<OtherType> cast() &&
        {
            return RefCountPtr<OtherType>{
                static_cast<OtherType*>(std::exchange(_reference, nullptr)), false};
        }

        template <typename OtherType>
        RefCountPtr<OtherType> cast() &
        {
            return RefCountPtr<OtherType>{static_cast<OtherType*>(_reference)};
        }

        friend void swap(RefCountPtr& left, RefCountPtr& right)
        {
            std::swap(left._reference, right._reference);
        }

        ReferencedType* operator->() const
        {
            assert(_reference);
            return _reference;
        }

        explicit operator bool() const
        {
            return isValid();
        }

        ReferencedType* get() const
        {
            return _reference;
        }

        bool isValid() const
        {
            return _reference;
        }

        uint32_t getRefCount() const
        {
            return _reference ? _reference->getRefCount() : 0;
        }

        bool operator==(const RefCountPtr&) const = default;

        bool operator==(ReferencedType* reference) const
        {
            return get() == reference;
        }

        void resetNoRelease()
        {
            _reference = nullptr;
        }

    private:
        ReferencedType* _reference = nullptr;

        template <typename OtherType>
        friend class RefCountPtr;
    };
}

namespace std
{
    template <typename T>
    struct hash<PlainEngine::RefCountPtr<T>>
    {
        std::size_t operator()(const PlainEngine::RefCountPtr<T>& pointer) const
        {
            return std::hash<T*>{}(pointer.get());
        }
    };
}
