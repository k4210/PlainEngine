#include "flag32.h"

#include <gtest/gtest.h>
#include <cstdint>

using PlainEngine::Flag32;

namespace
{
    enum class TestFlag : uint32_t
    {
        first = 1u << 0,
        second = 1u << 1,
        third = 1u << 2,
        high = 1u << 31
    };
}

TEST(Flag32Tests, AddsFlagsAndHandlesDuplicates)
{
    Flag32<TestFlag> flags{TestFlag::first};
    flags.add(TestFlag::first, TestFlag::second, TestFlag::third);

    EXPECT_TRUE(flags[TestFlag::first]);
    EXPECT_TRUE(flags.get(TestFlag::second));
    EXPECT_TRUE(flags.get(TestFlag::third));
    EXPECT_EQ(flags.getRawData(), 7u);
}

TEST(Flag32Tests, CombinesAndRemovesFlagMasks)
{
    const Flag32<TestFlag> first{TestFlag::first, TestFlag::second};
    const Flag32<TestFlag> second{TestFlag::second, TestFlag::third};
    const Flag32<TestFlag> combined = first | second;

    EXPECT_EQ(combined.getRawData(), 7u);
    EXPECT_EQ(
        Flag32<TestFlag>::Remove(combined, TestFlag::second).getRawData(),
        5u);
}

TEST(Flag32Tests, CombinesEnumValuesWithBitwiseOr)
{
    const Flag32<TestFlag> flags = TestFlag::first | TestFlag::third;

    EXPECT_TRUE(flags.get(TestFlag::first));
    EXPECT_TRUE(flags.get(TestFlag::third));
    EXPECT_EQ(flags.getRawData(), 5u);
}

TEST(Flag32Tests, SupportsRawDataResetAndHighBit)
{
    Flag32<TestFlag> flags{TestFlag::high};
    EXPECT_TRUE(flags.get(TestFlag::high));
    EXPECT_EQ(flags.getRawData(), 0x80000000u);

    flags.reset();
    EXPECT_EQ(flags.getRawData(), 0u);
}
