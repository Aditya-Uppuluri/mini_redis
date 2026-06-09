#include <gtest/gtest.h>
#include "LRUCache.h"

#include <string>
#include <optional>

// ═══════════════════════════════════════════════════════════════════════════════
//  Basic LRU functionality
// ═══════════════════════════════════════════════════════════════════════════════

TEST(LRUCacheBasic, InsertAndSize)
{
    LRUCache cache(3);
    EXPECT_EQ(cache.size(), 0u);
    cache.insert("A");
    cache.insert("B");
    EXPECT_EQ(cache.size(), 2u);
}

TEST(LRUCacheBasic, Contains)
{
    LRUCache cache(5);
    cache.insert("X");
    EXPECT_TRUE(cache.contains("X"));
    EXPECT_FALSE(cache.contains("Y"));
}

TEST(LRUCacheBasic, FullCheck)
{
    LRUCache cache(2);
    EXPECT_FALSE(cache.full());
    cache.insert("A");
    EXPECT_FALSE(cache.full());
    cache.insert("B");
    EXPECT_TRUE(cache.full());
}

// ═══════════════════════════════════════════════════════════════════════════════
//  Eviction correctness
// ═══════════════════════════════════════════════════════════════════════════════

TEST(LRUCacheEviction, EvictsLRUKey)
{
    LRUCache cache(3);
    cache.insert("A"); // LRU order: A
    cache.insert("B"); // LRU order: B A
    cache.insert("C"); // LRU order: C B A

    // Evict should remove A (LRU).
    auto evicted = cache.evict();
    ASSERT_TRUE(evicted.has_value());
    EXPECT_EQ(*evicted, "A");
}

TEST(LRUCacheEviction, EmptyEvictReturnsNullopt)
{
    LRUCache cache(3);
    EXPECT_FALSE(cache.evict().has_value());
}

TEST(LRUCacheEviction, EvictReducesSize)
{
    LRUCache cache(3);
    cache.insert("A");
    cache.insert("B");
    cache.evict();
    EXPECT_EQ(cache.size(), 1u);
}

// ═══════════════════════════════════════════════════════════════════════════════
//  Promotion (touch) correctness
// ═══════════════════════════════════════════════════════════════════════════════

TEST(LRUCachePromotion, TouchMovesToMRU)
{
    // Scenario from the spec:
    //   capacity = 3
    //   SET A  -> order: A
    //   SET B  -> order: B A
    //   SET C  -> order: C B A
    //   GET A  -> order: A C B   (A promoted)
    //   SET D  -> capacity full, evict B (LRU)
    //   Result: D A C  (B evicted, not A)

    LRUCache cache(3);
    cache.insert("A"); // A
    cache.insert("B"); // B A
    cache.insert("C"); // C B A

    cache.touch("A");  // A C B   ← A promoted

    // Now insert D: cache is full, evict LRU = B.
    auto evicted = cache.evict();
    ASSERT_TRUE(evicted.has_value());
    EXPECT_EQ(*evicted, "B");

    cache.insert("D"); // D A C
    EXPECT_TRUE(cache.contains("A"));
    EXPECT_TRUE(cache.contains("C"));
    EXPECT_TRUE(cache.contains("D"));
    EXPECT_FALSE(cache.contains("B"));
}

TEST(LRUCachePromotion, TouchNonExistentKeyIsNoop)
{
    LRUCache cache(5);
    cache.insert("X");
    cache.touch("GHOST"); // should not crash or corrupt state
    EXPECT_EQ(cache.size(), 1u);
    EXPECT_TRUE(cache.contains("X"));
}

// ═══════════════════════════════════════════════════════════════════════════════
//  Explicit remove
// ═══════════════════════════════════════════════════════════════════════════════

TEST(LRUCacheRemove, RemoveExistingKey)
{
    LRUCache cache(5);
    cache.insert("A");
    cache.insert("B");
    cache.remove("A");
    EXPECT_FALSE(cache.contains("A"));
    EXPECT_EQ(cache.size(), 1u);
}

TEST(LRUCacheRemove, RemoveMissingKeyIsNoop)
{
    LRUCache cache(5);
    cache.insert("A");
    cache.remove("GHOST"); // must not crash
    EXPECT_EQ(cache.size(), 1u);
}

TEST(LRUCacheRemove, EvictionAfterRemove)
{
    LRUCache cache(2);
    cache.insert("A");
    cache.insert("B");
    cache.remove("A"); // remove MRU explicitly

    // Now only B remains; evict should return B.
    auto ev = cache.evict();
    ASSERT_TRUE(ev.has_value());
    EXPECT_EQ(*ev, "B");
}

// ═══════════════════════════════════════════════════════════════════════════════
//  Duplicate insert (should re-promote, not double-insert)
// ═══════════════════════════════════════════════════════════════════════════════

TEST(LRUCacheInsert, DuplicateInsertPromotes)
{
    LRUCache cache(3);
    cache.insert("A");
    cache.insert("B");
    cache.insert("A"); // re-insert A — should just promote

    EXPECT_EQ(cache.size(), 2u); // still 2 distinct keys
    // A should now be MRU, so evict() gives B.
    auto ev = cache.evict();
    ASSERT_TRUE(ev.has_value());
    EXPECT_EQ(*ev, "B");
}
