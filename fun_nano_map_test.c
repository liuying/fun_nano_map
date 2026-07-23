/* ============================================================
 * fun_nano_map_test.c - 基本功能测试
 *
 * 编译运行：
 *   gcc -O2 -std=c99 -Wall -Wextra fun_nano_map.c fun_nano_map_test.c -o test
 *   ./test
 * ============================================================ */

#include "fun_nano_map.h"
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <stdlib.h>

/* 简单测试框架 */
static int g_pass = 0;
static int g_fail = 0;

#define TEST(name) \
    do { \
        printf("  [TEST] %s ... ", name); \
        fflush(stdout); \
    } while(0)

#define PASS() do { printf("PASS\n"); g_pass++; } while(0)
#define FAIL(msg) do { printf("FAIL (%s)\n", msg); g_fail++; } while(0)

/* ============================================================
 * 测试 1：基本 Raw Pointer 操作
 * ============================================================ */
static void test_raw_basic(void) {
    TEST("raw_basic");

    FUN_NANO_MAP_STACK(map);

    int obj1 = 42;
    int obj2 = 99;

    /* put */
    fun_nano_map_raw_put(map, &obj1, (void *)100);
    fun_nano_map_raw_put(map, &obj2, (void *)200);

    /* get */
    int found;
    void *v = fun_nano_map_raw_get(map, &obj1, &found);
    if (!found || v != (void *)100) { FAIL("get obj1"); return; }

    v = fun_nano_map_raw_get(map, &obj2, &found);
    if (!found || v != (void *)200) { FAIL("get obj2"); return; }

    /* get not exist */
    int obj3 = 0;
    v = fun_nano_map_raw_get(map, &obj3, &found);
    if (found) { FAIL("get nonexist should not found"); return; }

    /* update */
    fun_nano_map_raw_put(map, &obj1, (void *)111);
    v = fun_nano_map_raw_get(map, &obj1, &found);
    if (!found || v != (void *)111) { FAIL("update"); return; }

    /* remove */
    v = fun_nano_map_raw_remove(map, &obj1);
    if (v != (void *)111) { FAIL("remove return value"); return; }
    v = fun_nano_map_raw_get(map, &obj1, &found);
    if (found) { FAIL("get after remove"); return; }

    /* remove not exist */
    v = fun_nano_map_raw_remove(map, &obj3);
    if (v != NULL) { FAIL("remove nonexist should return NULL"); return; }

    fun_nano_map_clear(map);
    PASS();
}

/* ============================================================
 * 测试 2：基本 String 操作
 * ============================================================ */
static void test_str_basic(void) {
    TEST("str_basic");

    FUN_NANO_MAP_STACK(map);

    /* 短字符串（≤8字节 on 64-bit） */
    fun_nano_map_put(map, "k1", 2, (void *)10);
    fun_nano_map_put(map, "k2", 2, (void *)20);

    int found;
    void *v = fun_nano_map_get(map, "k1", 2, &found);
    if (!found || v != (void *)10) { FAIL("get k1"); return; }

    v = fun_nano_map_get(map, "k2", 2, &found);
    if (!found || v != (void *)20) { FAIL("get k2"); return; }

    /* 更新 */
    fun_nano_map_put(map, "k1", 2, (void *)11);
    v = fun_nano_map_get(map, "k1", 2, &found);
    if (!found || v != (void *)11) { FAIL("update k1"); return; }

    /* 长字符串（>8字节，走字符串池） */
    const char *long_key = "this_is_a_very_long_key_indeed";
    uint32_t long_len = (uint32_t)strlen(long_key);
    fun_nano_map_put(map, (char *)long_key, (int)long_len, (void *)999);

    v = fun_nano_map_get(map, (char *)long_key, (int)long_len, &found);
    if (!found || v != (void *)999) { FAIL("get long key"); return; }

    /* remove */
    v = fun_nano_map_remove(map, "k1", 2);
    if (v != (void *)11) { FAIL("remove k1"); return; }
    v = fun_nano_map_get(map, "k1", 2, &found);
    if (found) { FAIL("get k1 after remove"); return; }

    /* 相同哈希不同内容（碰撞测试） */
    fun_nano_map_put(map, "ab", 2, (void *)1);
    fun_nano_map_put(map, "ba", 2, (void *)2);
    v = fun_nano_map_get(map, "ab", 2, &found);
    if (!found || v != (void *)1) { FAIL("collision ab"); return; }
    v = fun_nano_map_get(map, "ba", 2, &found);
    if (!found || v != (void *)2) { FAIL("collision ba"); return; }

    fun_nano_map_clear(map);
    PASS();
}

/* ============================================================
 * 测试 3：clear 后内存归零、可重新使用
 * ============================================================ */
static void test_clear_and_reuse(void) {
    TEST("clear_and_reuse");

    FUN_NANO_MAP_STACK(map);

    /* 第一次使用 */
    int obj = 1;
    fun_nano_map_raw_put(map, &obj, (void *)42);
    fun_nano_map_put(map, "hello", 5, (void *)100);

    fun_nano_map_clear(map);

    /* clear 后应该完全为空 */
    int found;
    void *v = fun_nano_map_raw_get(map, &obj, &found);
    if (found) { FAIL("raw not cleared"); return; }

    v = fun_nano_map_get(map, "hello", 5, &found);
    if (found) { FAIL("str not cleared"); return; }

    /* 重新使用 */
    fun_nano_map_raw_put(map, &obj, (void *)77);
    v = fun_nano_map_raw_get(map, &obj, &found);
    if (!found || v != (void *)77) { FAIL("reuse after clear"); return; }

    fun_nano_map_clear(map);
    PASS();
}

/* ============================================================
 * 测试 4：size 查询 + 堆分配
 * ============================================================ */
static void test_size_and_heap_alloc(void) {
    TEST("size_and_heap_alloc");

    size_t sz = fun_nano_map_size();
    if (sz == 0) { FAIL("size should not be 0"); return; }

    /* 模拟用户用 malloc 分配 */
    fun_nano_map_t map = malloc(sz);
    if (!map) { FAIL("malloc failed"); return; }

    fun_nano_map_init(map);
    fun_nano_map_raw_put(map, (void *)1, (void *)2);
    fun_nano_map_put(map, "heap_key", 8, (void *)3);

    int found;
    void *v = fun_nano_map_raw_get(map, (void *)1, &found);
    if (!found || v != (void *)2) { FAIL("heap raw get"); return; }

    v = fun_nano_map_get(map, "heap_key", 8, &found);
    if (!found || v != (void *)3) { FAIL("heap str get"); return; }

    fun_nano_map_clear(map);
    free(map);

    PASS();
}

/* ============================================================
 * 测试 5：栈上大块数据 + 整数 Key 模拟
 * ============================================================ */
static void test_int_key_via_pointer(void) {
    TEST("int_key_via_pointer");

    FUN_NANO_MAP_STACK(map);

    /* 用指针存整数 Key（常见用法） */
    for (int i = 0; i < 20; i++) {
        void *k = (void *)(intptr_t)i;
        void *v = (void *)(intptr_t)(i * 10);
        fun_nano_map_raw_put(map, k, v);
    }

    for (int i = 0; i < 20; i++) {
        void *k = (void *)(intptr_t)i;
        int found;
        void *v = fun_nano_map_raw_get(map, k, &found);
        if (!found || v != (void *)(intptr_t)(i * 10)) {
            FAIL("int key mismatch");
            return;
        }
    }

    /* remove 一半 */
    for (int i = 0; i < 10; i++) {
        void *k = (void *)(intptr_t)i;
        fun_nano_map_raw_remove(map, k);
    }

    for (int i = 0; i < 10; i++) {
        void *k = (void *)(intptr_t)i;
        int found;
        fun_nano_map_raw_get(map, k, &found);
        if (found) { FAIL("should be removed"); return; }
    }

    for (int i = 10; i < 20; i++) {
        void *k = (void *)(intptr_t)i;
        int found;
        void *v = fun_nano_map_raw_get(map, k, &found);
        if (!found || v != (void *)(intptr_t)(i * 10)) {
            FAIL("remaining key mismatch");
            return;
        }
    }

    fun_nano_map_clear(map);
    PASS();
}

/* ============================================================
 * 测试 6：短字符串边界（刚好等于 sizeof(uintptr_t)）
 * ============================================================ */
static void test_short_string_boundary(void) {
    TEST("short_string_boundary");

    FUN_NANO_MAP_STACK(map);

    /* 7字节 (64-bit) 或 3字节 (32-bit) */
    char short_key[8] = "abcde";
    uint32_t short_len = (uint32_t)strlen(short_key);

    fun_nano_map_put(map, short_key, (int)short_len, (void *)42);
    int found;
    void *v = fun_nano_map_get(map, short_key, (int)short_len, &found);
    if (!found || v != (void *)42) { FAIL("short string"); return; }

    /* 修改原 buffer 不应影响已存储的值（自持） */
    short_key[0] = 'X';
    v = fun_nano_map_get(map, "abcde", 5, &found);
    if (!found || v != (void *)42) { FAIL("self-contained"); return; }

    fun_nano_map_clear(map);
    PASS();
}

/* ============================================================
 * 测试 7：短字符串最大边界（sizeof(uintptr_t)-1 字节）
 * ============================================================ */
static void test_short_string_max_boundary(void) {
    TEST("short_string_max_boundary");

    FUN_NANO_MAP_STACK(map);

    /* 64-bit: 7字节, 32-bit: 3字节 — 刚好是内联存储的最大长度 */
    char key[8];
    uint32_t max_short = (uint32_t)(sizeof(void *)) - 1;

    for (uint32_t len = 1; len <= max_short; len++) {
        /* 构造不同长度的字符串 */
        memset(key, 'a' + len, len);
        key[len] = '\0';

        fun_nano_map_put(map, key, (int)len, (void *)(uintptr_t)(len * 100));

        int found;
        void *v = fun_nano_map_get(map, key, (int)len, &found);
        (void)v; /* 消除未使用变量警告 */
        if (!found || v != (void *)(uintptr_t)(len * 100)) {
            FAIL("short string round-trip");
            return;
        }
    }

    /* 验证所有都还在 */
    for (uint32_t len = 1; len <= max_short; len++) {
        memset(key, 'a' + len, len);
        key[len] = '\0';
        int found;
        fun_nano_map_get(map, key, (int)len, &found);
        if (!found) { FAIL("short string persistence"); return; }
    }

    fun_nano_map_clear(map);
    PASS();
}

/* ============================================================
 * 测试 8：刚好超过短字符串边界（sizeof(uintptr_t) 字节 → 走池）
 * ============================================================ */
static void test_just_over_short_boundary(void) {
    TEST("just_over_short_boundary");

    FUN_NANO_MAP_STACK(map);

    /* 构造 sizeof(uintptr_t) 字节的字符串 → 必须走池存储 */
    uint32_t boundary = (uint32_t)sizeof(void *);
    char *key = malloc(boundary + 1);
    for (uint32_t i = 0; i < boundary; i++) key[i] = 'k';
    key[boundary] = '\0';

    fun_nano_map_put(map, key, (int)boundary, (void *)777);

    int found;
    void *v = fun_nano_map_get(map, key, (int)boundary, &found);
    if (!found || v != (void *)777) { FAIL("boundary string"); return; }

    /* 修改原 buffer，确认走的是池拷贝 */
    key[0] = 'X';
    char orig_key[8];
    memset(orig_key, 'k', boundary);
    v = fun_nano_map_get(map, orig_key, (int)boundary, &found);
    if (!found || v != (void *)777) { FAIL("pool self-contained"); return; }

    free(key);
    fun_nano_map_clear(map);
    PASS();
}

/* ============================================================
 * 测试 9：混合操作压力测试
 * ============================================================ */
static void test_mixed_stress(void) {
    TEST("mixed_stress");

    FUN_NANO_MAP_STACK(map);

    /* 交替插入 raw 和 str key */
    for (int i = 0; i < 50; i++) {
        void *k = (void *)(intptr_t)i;
        fun_nano_map_raw_put(map, k, (void *)(intptr_t)(i * 2));

        char str_key[16];
        sprintf(str_key, "key_%d", i);
        fun_nano_map_put(map, str_key, (int)strlen(str_key), (void *)(intptr_t)(i * 3));
    }

    /* 验证所有 raw */
    for (int i = 0; i < 50; i++) {
        void *k = (void *)(intptr_t)i;
        int found;
        void *v = fun_nano_map_raw_get(map, k, &found);
        if (!found || v != (void *)(intptr_t)(i * 2)) {
            FAIL("mixed raw verify");
            return;
        }
    }

    /* 验证所有 str */
    for (int i = 0; i < 50; i++) {
        char str_key[16];
        sprintf(str_key, "key_%d", i);
        int found;
        void *v = fun_nano_map_get(map, str_key, (int)strlen(str_key), &found);
        if (!found || v != (void *)(intptr_t)(i * 3)) {
            FAIL("mixed str verify");
            return;
        }
    }

    /* 删除一半 raw */
    for (int i = 0; i < 25; i++) {
        void *k = (void *)(intptr_t)i;
        fun_nano_map_raw_remove(map, k);
    }

    /* 删除一半 str */
    for (int i = 25; i < 50; i++) {
        char str_key[16];
        sprintf(str_key, "key_%d", i);
        fun_nano_map_remove(map, str_key, (int)strlen(str_key));
    }

    /* 验证剩余 */
    for (int i = 25; i < 50; i++) {
        void *k = (void *)(intptr_t)i;
        int found;
        void *v = fun_nano_map_raw_get(map, k, &found);
        (void)v;
        if (!found) { FAIL("remaining raw"); return; }
    }
    for (int i = 0; i < 25; i++) {
        char num[16];
        sprintf(num, "key_%d", i);
        int found;
        void *v = fun_nano_map_get(map, num, (int)strlen(num), &found);
        (void)v;
        if (!found) { FAIL("remaining str"); return; }
    }

    /* 重新插入（测试 realloc 路径） */
    for (int i = 50; i < 60; i++) {
        void *k = (void *)(intptr_t)i;
        fun_nano_map_raw_put(map, k, (void *)(intptr_t)i);
    }

    fun_nano_map_clear(map);
    PASS();
}

/* ============================================================
 * 测试 10：clear 后内存归零验证
 * ============================================================ */
static void test_clear_zero(void) {
    TEST("clear_zero");

    FUN_NANO_MAP_STACK(map);

    /* 填满数据触发分配 */
    for (int i = 0; i < 20; i++) {
        void *k = (void *)(intptr_t)i;
        fun_nano_map_raw_put(map, k, (void *)(intptr_t)i);
        char sk[16];
        sprintf(sk, "string_key_%d", i);
        fun_nano_map_put(map, sk, (int)strlen(sk), (void *)(intptr_t)i);
    }

    /* clear */
    fun_nano_map_clear(map);

    /* 验证全空 */
    for (int i = 0; i < 20; i++) {
        void *k = (void *)(intptr_t)i;
        int found;
        fun_nano_map_raw_get(map, k, &found);
        if (found) { FAIL("raw not cleared"); return; }

        char sk[16];
        sprintf(sk, "string_key_%d", i);
        fun_nano_map_get(map, sk, (int)strlen(sk), &found);
        if (found) { FAIL("str not cleared"); return; }
    }

    /* 再次使用（验证 clear 后 map 仍然可用） */
    fun_nano_map_raw_put(map, (void *)99, (void *)88);
    int found;
    void *v = fun_nano_map_raw_get(map, (void *)99, &found);
    if (!found || v != (void *)88) { FAIL("reuse after clear"); return; }

    fun_nano_map_clear(map);
    PASS();
}

/* ============================================================
 * 主函数
 * ============================================================ */
int main(void) {
    printf("========================================\n");
    printf("  fun_nano_map Test Suite\n");
    printf("========================================\n\n");

    test_raw_basic();
    test_str_basic();
    test_clear_and_reuse();
    test_size_and_heap_alloc();
    test_int_key_via_pointer();
    test_short_string_boundary();
    test_short_string_max_boundary();
    test_just_over_short_boundary();
    test_mixed_stress();
    test_clear_zero();

    printf("\n========================================\n");
    printf("  Result: %d passed, %d failed\n", g_pass, g_fail);
    printf("========================================\n\n");

    return g_fail == 0 ? 0 : 1;
}
