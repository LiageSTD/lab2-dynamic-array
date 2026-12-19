#include "../Array.h"
#include <gtest/gtest.h>
#include <cstdint>
#include <string>
#include <type_traits>
#include <utility>

TEST(ArrayTest, AppendStringsAcrossReallocations) {
    Array<std::string> a(1);
    const std::string values[] = {
        "first", std::string(100, 'a'), "", "fourth", std::string(256, 'b'),
        "sixth", "седьмая", "eighth", std::string(512, 'c')
    };

    for (int i = 0; i < 9; ++i) {
        const auto before = reinterpret_cast<std::uintptr_t>(a.begin());
        EXPECT_EQ(a.insert(values[i]), i);
        ASSERT_EQ(a.size(), i + 1);

        if (i == 1 || i == 2 || i == 4 || i == 8) {
            EXPECT_NE(reinterpret_cast<std::uintptr_t>(a.begin()), before);
        }
        for (int j = 0; j <= i; ++j) {
            EXPECT_EQ(a[j], values[j]) << "insert " << i << ", index " << j;
        }
    }
}

TEST(ArrayTest, EmptyAndZeroCapacity) {
    Array<int> a(0);
    EXPECT_EQ(a.size(), 0);
    EXPECT_FALSE(a.iterator().hasNext());
    EXPECT_FALSE(a.reverseIterator().hasNext());
    EXPECT_EQ(a.begin(), a.end());
    EXPECT_EQ(a.insert(42), 0);
    EXPECT_EQ(a[0], 42);
    a.remove(0);
    EXPECT_EQ(a.size(), 0);
}

TEST(ArrayTest, ReallocationWithInts) {
    Array<int> a(2);
    a.insert(10);
    const auto address = reinterpret_cast<std::uintptr_t>(a.begin());
    a.insert(20);
    EXPECT_EQ(reinterpret_cast<std::uintptr_t>(a.begin()), address);

    EXPECT_EQ(a.insert(30), 2);
    EXPECT_NE(reinterpret_cast<std::uintptr_t>(a.begin()), address);
    ASSERT_EQ(a.size(), 3);
    EXPECT_EQ(a[0], 10);
    EXPECT_EQ(a[1], 20);
    EXPECT_EQ(a[2], 30);
}

TEST(ArrayTest, ReallocationWithStrings) {
    Array<std::string> a(2);
    const std::string first(100, 'a');
    const std::string second(100, 'b');
    a.insert(first);
    a.insert(second);
    const auto address = reinterpret_cast<std::uintptr_t>(a.begin());

    EXPECT_EQ(a.insert(0, a[1]), 0);
    EXPECT_NE(reinterpret_cast<std::uintptr_t>(a.begin()), address);
    ASSERT_EQ(a.size(), 3);
    EXPECT_EQ(a[0], second);
    EXPECT_EQ(a[1], first);
    EXPECT_EQ(a[2], second);
}

TEST(ArrayTest, GrowthAndIndexing) {
    Array<int> a;
    for (int i = 0; i < 1000; ++i) {
        EXPECT_EQ(a.insert(i), i);
        a[i] *= 2;
    }
    const auto& view = a;
    ASSERT_EQ(view.size(), 1000);
    for (int i = 0; i < view.size(); ++i)
        EXPECT_EQ(view[i], 2 * i);
}

TEST(ArrayTest, InsertFromSameArrayAndRemove) {
    Array<std::string> a(2);
    a.insert("A");
    a.insert("B");
    EXPECT_EQ(a.insert(0, a[1]), 0);
    EXPECT_EQ(a.insert(1, a[2]), 1);
    EXPECT_EQ(a[0] + a[1] + a[2] + a[3], "BBAB");
    auto storage = a.begin();
    a.remove(1);
    a.remove(0);
    a.remove(1);
    EXPECT_EQ(a.begin(), storage);
    ASSERT_EQ(a.size(), 1);
    EXPECT_EQ(a[0], "A");
}

TEST(ArrayTest, IndependentCopies) {
    Array<std::string> a;
    a.insert("first");
    auto b = a;
    Array<std::string> c;
    c.insert("old");
    c = b;
    b[0] = "second";
    c[0] = "third";
    EXPECT_EQ(a[0], "first");
    EXPECT_EQ(b[0], "second");
    EXPECT_EQ(c[0], "third");
}

TEST(ArrayTest, MoveAndReuse) {
    Array<int> a;
    a.insert(7);
    auto storage = a.begin();
    Array<int> b(std::move(a));
    EXPECT_EQ(a.size(), 0);
    a.insert(9);
    a = std::move(b);
    EXPECT_EQ(a.begin(), storage);
    EXPECT_EQ(a[0], 7);
    EXPECT_EQ(b.size(), 0);
    b.insert(5);
    EXPECT_EQ(b[0], 5);
}

TEST(ArrayTest, Iteration) {
    Array<int> a;
    for (int i = 1; i <= 3; ++i)
        a.insert(i);
    for (auto it = a.iterator(); it.hasNext(); it.next())
        it.set(it.get() * 2);
    auto it = a.reverseIterator();
    EXPECT_EQ(*it++, 6);
    EXPECT_EQ(*it, 4);
    EXPECT_EQ(*++it, 2);
    ++it;
    EXPECT_FALSE(it.hasNext());
    for (auto& x : a)
        ++x;
    const auto& view = a;
    static_assert(std::is_same_v<decltype(*view.iterator()), const int&>);
    int digits = 0;
    for (auto i = view.reverseIterator(); i.hasNext(); ++i)
        digits = digits * 10 + i.get();
    EXPECT_EQ(digits, 753);
    EXPECT_EQ(view.iterator().get(), 3);
    EXPECT_EQ(view.cend() - view.cbegin(), 3);
}

struct Tracked {
    inline static int alive = 0;
    inline static int moves = 0;
    explicit Tracked(int) { ++alive; }
    Tracked(const Tracked&) { ++alive; }
    Tracked(Tracked&&) noexcept { ++alive; ++moves; }
    ~Tracked() { --alive; }
};

TEST(ArrayTest, MoveConstructionAndDestruction) {
    Tracked::moves = 0;
    {
        Array<Tracked> a(1);
        EXPECT_EQ(Tracked::alive, 0);
        a.insert(Tracked(1));
        EXPECT_EQ(Tracked::moves, 0);
        a.insert(Tracked(2));
        EXPECT_EQ(Tracked::moves, 2);
        EXPECT_EQ(Tracked::alive, 2);
        a.remove(0);
        EXPECT_EQ(Tracked::moves, 3);
        EXPECT_EQ(Tracked::alive, 1);
    }
    EXPECT_EQ(Tracked::alive, 0);
}

struct CopyOnly {
    int value;
    explicit CopyOnly(int n) : value(n) {}
    CopyOnly(const CopyOnly&) = default;
    CopyOnly(CopyOnly&&) = delete;
    CopyOnly& operator=(const CopyOnly&) = delete;
};

TEST(ArrayTest, CopyWithoutMoveOrAssignment) {
    Array<CopyOnly> a(1);
    a.insert(CopyOnly(1));
    a.insert(0, CopyOnly(2));
    EXPECT_EQ(a[0].value, 2);
    a.remove(0);
    EXPECT_EQ(a[0].value, 1);
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
