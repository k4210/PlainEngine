#include "vectorSBO.h"

#include <gtest/gtest.h>
#include <string>
#include <type_traits>

using PlainEngine::VectorSBO;

namespace
{
    struct TrackedValue
    {
        explicit TrackedValue(int value)
            : value(value)
        {
            ++liveCount;
        }

        TrackedValue(TrackedValue&& other) noexcept
            : value(other.value)
        {
            ++liveCount;
        }

        TrackedValue& operator=(TrackedValue&& other) noexcept
        {
            value = other.value;
            return *this;
        }

        ~TrackedValue()
        {
            --liveCount;
        }

        int value;
        static inline int liveCount = 0;
    };
}

TEST(VectorSBOTests, GrowsAndTracksElementLifetimes)
{
    TrackedValue::liveCount = 0;
    {
        VectorSBO<TrackedValue> values;
        EXPECT_EQ(values.capacity(), VectorSBO<TrackedValue>::kInlineCapacity);

        for (int value = 0; value < 32; ++value)
        {
            values.emplace_back(value);
        }
        EXPECT_EQ(values.size(), 32);
        EXPECT_EQ(TrackedValue::liveCount, 32);

        values.remove(2, false);
        EXPECT_EQ(values[2].value, 3);
        EXPECT_EQ(values.size(), 31);

        values.reset();
        EXPECT_EQ(TrackedValue::liveCount, 0);
        EXPECT_EQ(values.size(), 0);
    }
    EXPECT_EQ(TrackedValue::liveCount, 0);
}

TEST(VectorSBOTests, SupportsPopAndPreservesValuesAfterGrowth)
{
    VectorSBO<std::string> values;
    values.emplace_back("first");
    values.add(std::string{"second"});
    values.reserve(32);

    EXPECT_EQ(values[0], "first");
    EXPECT_EQ(values[1], "second");
    EXPECT_EQ(values.iterator_to_index(values.begin() + 1), 1);
    EXPECT_EQ(values.pop(), std::optional<std::string>{"second"});
    values.shrink();

    EXPECT_EQ(values.capacity(), VectorSBO<std::string>::kInlineCapacity);
    EXPECT_EQ(values[0], "first");
    EXPECT_EQ(values.pop(), std::optional<std::string>{"first"});
    EXPECT_FALSE(values.pop());
    EXPECT_EQ(values.size(), 0);
}

TEST(VectorSBOTests, RejectsUnsafeImplicitCopies)
{
    EXPECT_FALSE((std::is_copy_constructible_v<VectorSBO<int>>));
    EXPECT_FALSE((std::is_copy_assignable_v<VectorSBO<int>>));
    EXPECT_TRUE((std::is_move_constructible_v<VectorSBO<int>>));
    EXPECT_TRUE((std::is_move_assignable_v<VectorSBO<int>>));
}

TEST(VectorSBOTests, MovesHeapAllocation)
{
    VectorSBO<std::string> values;
    values.emplace_back("first");
    values.reserve(32);

    VectorSBO<std::string> moved{std::move(values)};

    EXPECT_EQ(moved.size(), 1);
    EXPECT_EQ(moved[0], "first");
    EXPECT_EQ(values.size(), 0);
}
