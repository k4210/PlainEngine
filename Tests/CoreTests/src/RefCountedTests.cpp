#include "refCounted.h"

#include <gtest/gtest.h>
#include <cstdint>
#include <utility>

using PlainEngine::RefCountPtr;
using PlainEngine::RefCounted;

namespace
{
    struct TestObject : RefCounted<TestObject>
    {
        explicit TestObject(int& destroyedCount)
            : destroyedCount(destroyedCount)
        {
        }

        ~TestObject()
        {
            ++destroyedCount;
        }

        int& destroyedCount;
    };

    struct DerivedObject;

    struct BaseObject : RefCounted<DerivedObject>
    {
    };

    struct DerivedObject : BaseObject
    {
    };

    struct CallbackObject : RefCounted<CallbackObject>
    {
        explicit CallbackObject(int& callbackCount)
            : callbackCount(callbackCount)
        {
        }

        void onRefCountZero()
        {
            ++callbackCount;
            delete this;
        }

        int& callbackCount;
    };
}

TEST(RefCountedTests, CopiesAndReleasesReferences)
{
    int destroyedCount = 0;
    auto* const object = new TestObject{destroyedCount};
    {
        RefCountPtr<TestObject> first{object};
        EXPECT_EQ(first.getRefCount(), uint32_t{1});
        {
            RefCountPtr<TestObject> second{first};
            EXPECT_EQ(second.getRefCount(), uint32_t{2});
        }
        EXPECT_EQ(first.getRefCount(), uint32_t{1});
    }

    EXPECT_EQ(destroyedCount, 1);
}

TEST(RefCountedTests, MoveAssignmentHandlesSelfMoveAndReleasesOldObject)
{
    int destroyedCount = 0;
    RefCountPtr<TestObject> first{new TestObject{destroyedCount}};
    RefCountPtr<TestObject> second{new TestObject{destroyedCount}};
    TestObject* const firstObject = first.get();

    first = std::move(first);
    EXPECT_EQ(first.get(), firstObject);
    EXPECT_EQ(first.getRefCount(), uint32_t{1});

    first = std::move(second);
    EXPECT_FALSE(second);
    EXPECT_EQ(destroyedCount, 1);
    EXPECT_EQ(first.getRefCount(), uint32_t{1});
}

TEST(RefCountedTests, CastsWithoutLosingOwnership)
{
    RefCountPtr<DerivedObject> derived{new DerivedObject};
    RefCountPtr<BaseObject> base = derived.cast<BaseObject>();
    EXPECT_EQ(derived.getRefCount(), uint32_t{2});

    RefCountPtr<DerivedObject> moved = std::move(base).cast<DerivedObject>();
    EXPECT_FALSE(base);
    EXPECT_EQ(moved.getRefCount(), uint32_t{2});
    EXPECT_TRUE(derived);
}

TEST(RefCountedTests, HashesByUnderlyingPointer)
{
    int destroyedCount = 0;
    RefCountPtr<TestObject> pointer{new TestObject{destroyedCount}};
    const std::size_t pointerHash =
        std::hash<TestObject*>{}(pointer.get());

    EXPECT_EQ(std::hash<RefCountPtr<TestObject>>{}(pointer), pointerHash);
}

TEST(RefCountedTests, CallsCustomCallbackWhenCountReachesZero)
{
    int callbackCount = 0;
    {
        RefCountPtr<CallbackObject> pointer{new CallbackObject{callbackCount}};
        EXPECT_EQ(pointer.getRefCount(), uint32_t{1});
    }

    EXPECT_EQ(callbackCount, 1);
}
