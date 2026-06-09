#include <gtest/gtest.h>
#include "KeyValueStore.h"

#include <thread>
#include <vector>
#include <string>
#include <chrono>

// ═══════════════════════════════════════════════════════════════════════════════
//  Basic SET / GET / DEL / EXISTS
// ═══════════════════════════════════════════════════════════════════════════════

TEST(KVStoreBasic, SetAndGet)
{
    KeyValueStore store;
    store.set("name", "aditya");
    auto val = store.get("name");
    ASSERT_TRUE(val.has_value());
    EXPECT_EQ(*val, "aditya");
}

TEST(KVStoreBasic, GetMissingKey)
{
    KeyValueStore store;
    auto val = store.get("ghost");
    EXPECT_FALSE(val.has_value());
}

TEST(KVStoreBasic, Overwrite)
{
    KeyValueStore store;
    store.set("k", "v1");
    store.set("k", "v2");
    auto val = store.get("k");
    ASSERT_TRUE(val.has_value());
    EXPECT_EQ(*val, "v2");
}

TEST(KVStoreBasic, Delete)
{
    KeyValueStore store;
    store.set("k", "v");
    EXPECT_TRUE(store.del("k"));
    EXPECT_FALSE(store.del("k")); // already gone
    EXPECT_FALSE(store.get("k").has_value());
}

TEST(KVStoreBasic, Exists)
{
    KeyValueStore store;
    store.set("x", "1");
    EXPECT_TRUE(store.exists("x"));
    store.del("x");
    EXPECT_FALSE(store.exists("x"));
}

TEST(KVStoreBasic, Size)
{
    KeyValueStore store;
    EXPECT_EQ(store.size(), 0u);
    store.set("a", "1");
    store.set("b", "2");
    EXPECT_EQ(store.size(), 2u);
    store.del("a");
    EXPECT_EQ(store.size(), 1u);
}

// ═══════════════════════════════════════════════════════════════════════════════
//  TTL / Expiry
// ═══════════════════════════════════════════════════════════════════════════════

TEST(KVStoreTTL, KeyExpiresAfterTTL)
{
    KeyValueStore store;
    store.set("tmp", "value", 1); // 1 second TTL

    // Still alive immediately.
    EXPECT_TRUE(store.get("tmp").has_value());

    // Wait for expiry.
    std::this_thread::sleep_for(std::chrono::milliseconds(1200));

    EXPECT_FALSE(store.get("tmp").has_value());
    EXPECT_FALSE(store.exists("tmp"));
}

TEST(KVStoreTTL, NonExpiredKeySurvives)
{
    KeyValueStore store;
    store.set("perm", "forever");
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    EXPECT_TRUE(store.get("perm").has_value());
}

TEST(KVStoreTTL, TTLCommandReturnsMinusOneForNoPersistentKey)
{
    KeyValueStore store;
    store.set("no_ttl", "abc");
    EXPECT_EQ(store.ttl("no_ttl"), -1); // no expiry set → -1
}

TEST(KVStoreTTL, TTLCommandReturnsMinusTwoForMissingKey)
{
    KeyValueStore store;
    EXPECT_EQ(store.ttl("missing"), -2);
}

TEST(KVStoreTTL, TTLDecreasesOverTime)
{
    KeyValueStore store;
    store.set("countdown", "go", 5);
    long long t1 = store.ttl("countdown");
    std::this_thread::sleep_for(std::chrono::seconds(1));
    long long t2 = store.ttl("countdown");
    EXPECT_GT(t1, t2); // t1 should be larger
}

// ═══════════════════════════════════════════════════════════════════════════════
//  Concurrency: 10 reader threads + 5 writer threads
// ═══════════════════════════════════════════════════════════════════════════════

TEST(KVStoreConcurrency, ReadersAndWriters)
{
    KeyValueStore store;

    // Seed some initial keys.
    for (int i = 0; i < 20; ++i)
        store.set("key" + std::to_string(i), "init");

    std::atomic<bool> running{true};
    std::vector<std::thread> threads;

    // 5 writer threads: each continuously overwrites keys.
    for (int w = 0; w < 5; ++w)
    {
        threads.emplace_back([&, w]()
        {
            for (int iter = 0; iter < 200 && running; ++iter)
            {
                int idx = (w * 200 + iter) % 20;
                store.set("key" + std::to_string(idx),
                          "writer" + std::to_string(w));
            }
        });
    }

    // 10 reader threads: each continuously reads keys.
    for (int r = 0; r < 10; ++r)
    {
        threads.emplace_back([&, r]()
        {
            for (int iter = 0; iter < 500 && running; ++iter)
            {
                int idx = (r * 500 + iter) % 20;
                auto val = store.get("key" + std::to_string(idx));
                // Value must be either the init value or one of the writer values,
                // or nullopt (if evicted) — the important thing is no crash/data race.
                (void)val;
            }
        });
    }

    for (auto& t : threads)
        t.join();

    running = false;

    // Store should still be functional after concurrent access.
    store.set("post_test", "ok");
    EXPECT_EQ(store.get("post_test").value_or(""), "ok");
}

// ═══════════════════════════════════════════════════════════════════════════════
//  Namespace keys (Level 2 stretch goal — just convention)
// ═══════════════════════════════════════════════════════════════════════════════

TEST(KVStoreNamespace, ColonSeparatedKeys)
{
    KeyValueStore store;
    store.set("users:1", "Alice");
    store.set("users:2", "Bob");

    EXPECT_EQ(store.get("users:1").value_or(""), "Alice");
    EXPECT_EQ(store.get("users:2").value_or(""), "Bob");
    EXPECT_FALSE(store.exists("users:3"));
}
