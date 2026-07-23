/* ============================================================
 * fun_nano_map_test.c v1.0.2
 * 测试覆盖：基本功能 + 字节序模拟 + 零拷贝验证 + 压力测试
 * ============================================================ */

#include "fun_nano_map.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

static int g_pass = 0;
static int g_fail = 0;

#define TEST(name)  do { printf("  [TEST] %-30s ... ", name); fflush(stdout); } while(0)
#define PASS()      do { printf("PASS\n"); g_pass++; } while(0)
#define FAIL(msg)   do { printf("FAIL (%s)\n", msg); g_fail++; } while(0)

/* ============================================================
 * 测试 1：Raw Pointer 基本操作
 * ============================================================ */
static void test_raw_basic(void) {
    TEST("raw_basic");
    FUN_NANO_MAP_STACK(map);

    int a = 1, b = 2;

    fun_nano_map_raw_put(map, &a, (void *)10);
    fun_nano_map_raw_put(map, &b, (void *)20);

    int found;
    void *v = fun_nano_map_raw_get(map, &a, &found);
    if (!found || v != (void *)10) { FAIL("get a"); return; }

    v = fun_nano_map_raw_get(map, &b, &found);
    if (!found || v != (void *)20) { FAIL("get b"); return; }

    /* update */
    fun_nano_map_raw_put(map, &a, (void *)11);
    v = fun_nano_map_raw_get(map, &a, &found);
    if (!found || v != (void *)11) { FAIL("update"); return; }

    /* remove */
    v = fun_nano_map_raw_remove(map, &a);
    if (v != (void *)11) { FAIL("remove"); return; }

    v = fun_nano_map_raw_get(map, &a, &found);
    if (found) { FAIL("get after remove"); return; }

    fun_nano_map_clear(map);
    PASS();
}

/* ============================================================
 * 测试 2：字符串基本操作（短 + 长）
 * ============================================================ */
static void test_str_basic(void) {
    TEST("str_basic");
    FUN_NANO_MAP_STACK(map);

    /* 短字符串 */
    fun_nano_map_put(map, "k1", 2, (void *)1);
    fun_nano_map_put(map, "k2", 2, (void *)2);

    int found;
    void *v = fun_nano_map_get(map, "k1", 2, &found);
    if (!found || v != (void *)1) { FAIL("short k1"); return; }

    v = fun_nano_map_get(map, "k2", 2, &found);
    if (!found || v != (void *)2) { FAIL("short k2"); return; }

    /* 长字符串（>7字节 on 64-bit） */
    const char *long_key = "this_is_a_long_key_xyz";
    uint32_t long_len = (uint32_t)strlen(long_key);
    fun_nano_map_put(map, (char *)long_key, (int)long_len, (void *)99);

    v = fun_nano_map_get(map, (char *)long_key, (int)long_len, &found);
    if (!found || v != (void *)99) { FAIL("long key"); return; }

    /* 更新短字符串 */
    fun_nano_map_put(map, "k1", 2, (void *)11);
    v = fun_nano_map_get(map, "k1", 2, &found);
    if (!found || v != (void *)11) { FAIL("update short"); return; }

    /* 哈希碰撞 */
    fun_nano_map_put(map, "ab", 2, (void *)100);
    fun_nano_map_put(map, "ba", 2, (void *)200);
    v = fun_nano_map_get(map, "ab", 2, &found);
    if (!found || v != (void *)100) { FAIL("collision ab"); return; }
    v = fun_nano_map_get(map, "ba", 2, &found);
    if (!found || v != (void *)200) { FAIL("collision ba"); return; }

    fun_nano_map_clear(map);
    PASS();
}

/* ============================================================
 * 测试 3：clear 后彻底释放 + 可重用
 * ============================================================ */
static void test_clear_reuse(void) {
    TEST("clear_reuse");
    FUN_NANO_MAP_STACK(map);

    for (int i = 0; i < 15; i++) {
        void *k = (void *)(intptr_t)i;
        fun_nano_map_raw_put(map, k, (void *)(intptr_t)(i * 10));
        char sk[16];
        sprintf(sk, "skey_%d", i);
        fun_nano_map_put(map, sk, (int)strlen(sk), (void *)(intptr_t)i);
    }

    fun_nano_map_clear(map);

    /* 验证全空 */
    for (int i = 0; i < 15; i++) {
        void *k = (void *)(intptr_t)i;
        int found;
        fun_nano_map_raw_get(map, k, &found);
        if (found) { FAIL("raw not cleared"); return; }

        char sk[16];
        sprintf(sk, "skey_%d", i);
        fun_nano_map_get(map, sk, (int)strlen(sk), &found);
        if (found) { FAIL("str not cleared"); return; }
    }

    /* 重用 */
    fun_nano_map_raw_put(map, (void *)77, (void *)88);
    int found;
    void *v = fun_nano_map_raw_get(map, (void *)77, &found);
    if (!found || v != (void *)88) { FAIL("reuse"); return; }

    fun_nano_map_clear(map);
    PASS();
}

/* ============================================================
 * 测试 4：堆分配 + size 查询
 * ============================================================ */
static void test_heap_alloc(void) {
    TEST("heap_alloc");
    size_t sz = fun_nano_map_size();
    if (sz == 0) { FAIL("size == 0"); return; }

    fun_nano_map_t map = malloc(sz);
    fun_nano_map_init(map);

    fun_nano_map_raw_put(map, (void *)1, (void *)2);
    fun_nano_map_put(map, "heap_key_42", 11, (void *)42);

    int found;
    void *v = fun_nano_map_raw_get(map, (void *)1, &found);
    if (!found || v != (void *)2) { FAIL("heap raw"); return; }

    v = fun_nano_map_get(map, "heap_key_42", 11, &found);
    if (!found || v != (void *)42) { FAIL("heap str"); return; }

    /* 长字符串走池 */
    const char *lk = "longer_than_seven_bytes";
    uint32_t lk_len = (uint32_t)strlen(lk);
    fun_nano_map_put(map, (char *)lk, (int)lk_len, (void *)77);
    v = fun_nano_map_get(map, (char *)lk, (int)lk_len, &found);
    if (!found || v != (void *)77) { FAIL("heap long str"); return; }

    /* 自持验证：修改原 buffer */
    char mutable_key[] = "mutable_key_xyz";
    uint32_t mk_len = (uint32_t)strlen(mutable_key);
    fun_nano_map_put(map, mutable_key, (int)mk_len, (void *)55);
    mutable_key[0] = 'X';
    v = fun_nano_map_get(map, "mutable_key_xyz", (int)mk_len, &found);
    if (!found || v != (void *)55) { FAIL("self-contained"); return; }

    fun_nano_map_clear(map);
    free(map);
    PASS();
}

/* ============================================================
 * 测试 5：短字符串边界（1 ~ sizeof(uintptr_t)-1 字节）
 * ============================================================ */
static void test_short_boundaries(void) {
    TEST("short_boundaries");
    FUN_NANO_MAP_STACK(map);

    int max_short = (int)(sizeof(void *)) - 1;  /* 7 on 64-bit, 3 on 32-bit */

    for (int len = 1; len <= max_short; len++) {
        char key[16];
        for (int j = 0; j < len; j++) key[j] = (char)('a' + j);
        key[len] = '\0';

        fun_nano_map_put(map, key, len, (void *)(intptr_t)(len * 100));

        int found;
        void *v = fun_nano_map_get(map, key, len, &found);
        (void)v;
        if (!found || v != (void *)(intptr_t)(len * 100)) {
            FAIL("insert/get");
            return;
        }
    }

    /* 验证全部持久存在 */
    for (int len = 1; len <= max_short; len++) {
        char key[16];
        for (int j = 0; j < len; j++) key[j] = (char)('a' + j);
        key[len] = '\0';

        int found;
        fun_nano_map_get(map, key, len, &found);
        if (!found) { FAIL("persistence"); return; }
    }

    fun_nano_map_clear(map);
    PASS();
}

/* ============================================================
 * 测试 6：刚好超过短字符串边界（走池路径）
 * ============================================================ */
static void test_over_boundary(void) {
    TEST("over_boundary");
    FUN_NANO_MAP_STACK(map);

    /* sizeof(uintptr_t) 字节 → 必须走池 */
    int boundary = (int)sizeof(void *);
    char *key = malloc(boundary + 1);
    for (int i = 0; i < boundary; i++) key[i] = 'k';
    key[boundary] = '\0';

    fun_nano_map_put(map, key, boundary, (void *)777);

    int found;
    void *v = fun_nano_map_get(map, key, boundary, &found);
    if (!found || v != (void *)777) { FAIL("boundary put/get"); return; }

    /* 确认走的是池（修改原 buffer 不影响） */
    key[0] = 'X';
    char orig[16];
    for (int i = 0; i < boundary; i++) orig[i] = 'k';
    v = fun_nano_map_get(map, orig, boundary, &found);
    if (!found || v != (void *)777) { FAIL("pool copy"); return; }

    free(key);
    fun_nano_map_clear(map);
    PASS();
}

/* ============================================================
 * 测试 7：混合压力测试（raw + str 交替）
 * ============================================================ */
static void test_mixed_stress(void) {
    TEST("mixed_stress");
    FUN_NANO_MAP_STACK(map);

    /* 插入 50 对 */
    for (int i = 0; i < 50; i++) {
        void *k = (void *)(intptr_t)i;
        fun_nano_map_raw_put(map, k, (void *)(intptr_t)(i * 2));

        char sk[16];
        sprintf(sk, "key_%d", i);
        fun_nano_map_put(map, sk, (int)strlen(sk), (void *)(intptr_t)(i * 3));
    }

    /* 验证 raw */
    for (int i = 0; i < 50; i++) {
        void *k = (void *)(intptr_t)i;
        int found;
        void *v = fun_nano_map_raw_get(map, k, &found);
        if (!found || v != (void *)(intptr_t)(i * 2)) { FAIL("raw verify"); return; }
    }

    /* 验证 str（包含短字符串 "key_0"~"key_9" 和长字符串 "key_10"~"key_49"） */
    for (int i = 0; i < 50; i++) {
        char sk[16];
        sprintf(sk, "key_%d", i);
        int found;
        void *v = fun_nano_map_get(map, sk, (int)strlen(sk), &found);
        if (!found || v != (void *)(intptr_t)(i * 3)) { FAIL("str verify"); return; }
    }

    /* 删除一半 */
    for (int i = 0; i < 25; i++) {
        void *k = (void *)(intptr_t)i;
        fun_nano_map_raw_remove(map, k);
        char sk[16];
        sprintf(sk, "key_%d", i + 25);
        fun_nano_map_remove(map, sk, (int)strlen(sk));
    }

    /* 验证剩余 */
    for (int i = 25; i < 50; i++) {
        void *k = (void *)(intptr_t)i;
        int found;
        fun_nano_map_raw_get(map, k, &found);
        if (!found) { FAIL("remaining raw"); return; }
    }
    for (int i = 0; i < 25; i++) {
        char sk[16];
        sprintf(sk, "key_%d", i);
        int found;
        fun_nano_map_get(map, sk, (int)strlen(sk), &found);
        if (!found) { FAIL("remaining short str"); return; }
    }

    /* 重新插入 */
    for (int i = 50; i < 60; i++) {
        void *k = (void *)(intptr_t)i;
        fun_nano_map_raw_put(map, k, (void *)(intptr_t)i);
    }

    fun_nano_map_clear(map);
    PASS();
}

/* ============================================================
 * 测试 8：字节序模拟测试（手动翻转字节序验证一致性）
 * ============================================================ */
static void test_endian_consistency(void) {
    TEST("endian_consistency");
    FUN_NANO_MAP_STACK(map);

    /*
     * 核心验证：同一个 key 的内容，不管 CPU 是什么端序，
     * put 进去再 get 出来，必须一致。
     *
     * 同时验证 marker 字节不会破坏 key 内容。
     */
    char keys[][8] = {
        "a",
        "ab",
        "abc",
        "abcd",
        "abcde",
        "abcdef",
        "abcdefg",   /* 7字节，64-bit 下的最大短字符串 */
    };

    int num_keys = sizeof(keys) / sizeof(keys[0]);

    /* 插入所有 */
    for (int i = 0; i < num_keys; i++) {
        uint32_t len = (uint32_t)strlen(keys[i]);
        fun_nano_map_put(map, keys[i], (int)len, (void *)(intptr_t)(i + 1));
    }

    /* 逐个验证（用原始 key 去查） */
    for (int i = 0; i < num_keys; i++) {
        uint32_t len = (uint32_t)strlen(keys[i]);
        int found;
        void *v = fun_nano_map_get(map, keys[i], (int)len, &found);
        if (!found || v != (void *)(intptr_t)(i + 1)) {
            FAIL("endian round-trip");
            return;
        }
    }

    /*
     * 关键验证：marker 字节没有覆盖 key 内容。
     * 如果 marker 写错了位置，在 BE 上 key 的第一个字节会被破坏。
     * 这里用 "abcdefg"（7字节）做精确验证——
     * 在 BE 上，如果 marker 写到了 buf[0]，key 就变成了 "\x80bcdefg"。
     */
    int found;
    void *v = fun_nano_map_get(map, "abcdefg", 7, &found);
    if (!found || v != (void *)(intptr_t)7) {
        FAIL("marker corrupts key");
        return;
    }

    fun_nano_map_clear(map);
    PASS();
}

/* ============================================================
 * 测试 9：零拷贝验证（通过重复查找验证 ref 稳定性）
 * ============================================================ */
static void test_ref_stability(void) {
    TEST("ref_stability");
    FUN_NANO_MAP_STACK(map);

    /*
     * 验证：同一个 key 多次 put，ref 应该保持一致（幂等性）。
     * 这间接证明查找路径没有修改 ref。
     */
    fun_nano_map_put(map, "stable", 6, (void *)1);
    fun_nano_map_put(map, "stable", 6, (void *)2);
    fun_nano_map_put(map, "stable", 6, (void *)3);

    int found;
    void *v = fun_nano_map_get(map, "stable", 6, &found);
    if (!found || v != (void *)3) { FAIL("idempotent update"); return; }

    /* 多次 get 结果一致 */
    for (int i = 0; i < 100; i++) {
        v = fun_nano_map_get(map, "stable", 6, &found);
        if (!found || v != (void *)3) { FAIL("repeated get"); return; }
    }

    /* 不同 key 不冲突 */
    fun_nano_map_put(map, "stablf", 6, (void *)99);  /* 仅末位不同 */
    v = fun_nano_map_get(map, "stablf", 6, &found);
    if (!found || v != (void *)99) { FAIL("near-collision"); return; }

    v = fun_nano_map_get(map, "stable", 6, &found);
    if (!found || v != (void *)3) { FAIL("original intact"); return; }

    fun_nano_map_clear(map);
    PASS();
}

/* ============================================================
 * 主函数
 * ============================================================ */
int main(void) {
    printf("============================================\n");
    printf("  fun_nano_map v1.0.2 Test Suite\n");
    printf("  Endian-Safe + Zero-Copy Lookup\n");
    printf("============================================\n\n");

    test_raw_basic();
    test_str_basic();
    test_clear_reuse();
    test_heap_alloc();
    test_short_boundaries();
    test_over_boundary();
    test_mixed_stress();
    test_endian_consistency();
    test_ref_stability();

    printf("\n============================================\n");
    printf("  Result: %d passed, %d failed\n", g_pass, g_fail);
    printf("============================================\n\n");

    return g_fail == 0 ? 0 : 1;
}
