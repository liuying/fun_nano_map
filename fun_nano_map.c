/* ============================================================
 * fun_nano_map.c - 实现
 *
 * 编译：
 *   gcc -O2 -std=c99 -Wall -Wextra -c fun_nano_map.c
 *
 * 跨平台：x86 32/64, ARM 32/64, 龙芯（LoongArch/MIPS）
 * 线程模型：单线程私有，无需加锁
 * ============================================================ */

#include "fun_nano_map.h"
#include <string.h>
#include <stdlib.h>

/* ---- 内部常量 ---- */
#define NM_MIN_CAP     4       /* 最小初始容量（2的幂） */
#define NM_POOL_INIT   32      /* 字符串池初始容量 */
#define NM_SHORT_STR_BIT (1ULL << (sizeof(uintptr_t) * 8 - 1))

/* 判断 str_ref 是否为短字符串（最高位为1） */
#define IS_SHORT_STR(r) (((r) & NM_SHORT_STR_BIT) != 0)

/* 值类型：兼容指针和整数 */
typedef uintptr_t slot_val_t;

/* ============================================================
 * 字符串池：长字符串连续存储，避免独立 malloc 的头开销
 * ============================================================ */
typedef struct {
    char     *buf;     /* 池内存块 */
    uint32_t  used;    /* 已用字节数 */
    uint32_t  cap;     /* 总容量 */
} str_pool_t;

/* FNV-1a 哈希，纯 C 实现，无平台依赖 */
static uint32_t str_hash(const char *s, uint32_t len) {
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < len; ++i) {
        h ^= (uint8_t)s[i];
        h *= 16777619u;
    }
    return h;
}

/* 追加字符串到池，返回偏移；失败返回 (uint32_t)-1 */
static uint32_t pool_push(str_pool_t *p, const char *s, uint32_t len) {
    if (!p->buf) {
        p->cap = NM_POOL_INIT;
        p->buf = malloc(p->cap);
        if (!p->buf) return (uint32_t)-1;
    }
    if (p->used + len > p->cap) {
        uint32_t new_cap = p->cap * 2;
        while (new_cap < p->used + len) new_cap *= 2;
        char *nb = realloc(p->buf, new_cap);
        if (!nb) return (uint32_t)-1;
        p->buf = nb;
        p->cap = new_cap;
    }
    uint32_t off = p->used;
    memcpy(p->buf + off, s, len);
    p->used += len;
    return off;
}

/* 释放字符串池 */
static void pool_free(str_pool_t *p) {
    free(p->buf);
    p->buf = NULL;
    p->used = 0;
    p->cap = 0;
}

/* ============================================================
 * 字符串槽
 * ============================================================ */
typedef struct {
    uint32_t   hash;     /* 预计算哈希，加速比较 */
    uint32_t   len;      /* 字符串长度 */
    uintptr_t  ref;      /* 短字符串：高位置1 + 内容；长字符串：池偏移 */
    slot_val_t val;      /* 值 */
} str_slot_t;

typedef struct {
    str_slot_t *slots;   /* 条目数组 */
    str_pool_t  pool;    /* 字符串池（仅长字符串使用） */
    uint32_t    count;   /* 当前条目数 */
    uint32_t    cap;     /* 条目数组容量 */
} str_map_t;

/* 线性查找字符串槽 */
static str_slot_t *str_find(str_map_t *m, const char *key, uint32_t len, uint32_t hash) {
    for (uint32_t i = 0; i < m->count; ++i) {
        str_slot_t *s = &m->slots[i];
        if (s->hash != hash || s->len != len) continue;
        const char *stored =
            IS_SHORT_STR(s->ref) ? (const char *)&s->ref : m->pool.buf + s->ref;
        if (memcmp(stored, key, len) == 0) return s;
    }
    return NULL;
}

/* 确保字符串条目数组有空间 */
static int str_ensure(str_map_t *m) {
    if (m->count < m->cap) return 0;
    uint32_t new_cap = m->cap ? m->cap * 2 : NM_MIN_CAP;
    str_slot_t *ns = realloc(m->slots, new_cap * sizeof(*ns));
    if (!ns) return -1;
    m->slots = ns;
    m->cap = new_cap;
    return 0;
}

/* ============================================================
 * Raw Pointer 槽
 * ============================================================ */
typedef struct {
    void     *key;     /* 指针 Key（按地址比较） */
    slot_val_t val;    /* 值 */
} ptr_slot_t;

typedef struct {
    ptr_slot_t *slots;  /* 条目数组 */
    uint32_t    count;  /* 当前条目数 */
    uint32_t    cap;    /* 条目数组容量 */
} ptr_map_t;

/* 线性查找指针槽 */
static ptr_slot_t *ptr_find(ptr_map_t *m, void *key) {
    for (uint32_t i = 0; i < m->count; ++i) {
        if (m->slots[i].key == key) return &m->slots[i];
    }
    return NULL;
}

/* 确保指针条目数组有空间 */
static int ptr_ensure(ptr_map_t *m) {
    if (m->count < m->cap) return 0;
    uint32_t new_cap = m->cap ? m->cap * 2 : NM_MIN_CAP;
    ptr_slot_t *ns = realloc(m->slots, new_cap * sizeof(*ns));
    if (!ns) return -1;
    m->slots = ns;
    m->cap = new_cap;
    return 0;
}

/* ============================================================
 * 对外不透明结构
 * ============================================================ */
struct fun_nano_map_s {
    ptr_map_t ptr_map;   /* Slot A：Raw Pointer Key（高频路径） */
    str_map_t str_map;   /* Slot B：String Key（低频路径） */
};

/* ============================================================
 * 对外 API 实现
 * ============================================================ */

size_t fun_nano_map_size(void) {
    return sizeof(struct fun_nano_map_s);
}

void fun_nano_map_init(fun_nano_map_t m) {
    struct fun_nano_map_s *nm = (struct fun_nano_map_s *)m;
    nm->ptr_map = (ptr_map_t){0};
    nm->str_map = (str_map_t){0};
}

void fun_nano_map_clear(fun_nano_map_t m) {
    struct fun_nano_map_s *nm = (struct fun_nano_map_s *)m;

    free(nm->ptr_map.slots);
    free(nm->str_map.slots);
    pool_free(&nm->str_map.pool);

    /* 彻底重置为零状态，capacity 归零 */
    nm->ptr_map = (ptr_map_t){0};
    nm->str_map = (str_map_t){0};
}

/* ---- Raw Pointer API（零拷贝，地址比较） ---- */

void fun_nano_map_raw_put(fun_nano_map_t m, void *key, void *val) {
    struct fun_nano_map_s *nm = (struct fun_nano_map_s *)m;
    ptr_map_t *pm = &nm->ptr_map;

    ptr_slot_t *s = ptr_find(pm, key);
    if (s) {
        s->val = (slot_val_t)val;
        return;
    }

    if (ptr_ensure(pm) != 0) return;
    pm->slots[pm->count++] = (ptr_slot_t){key, (slot_val_t)val};
}

void *fun_nano_map_raw_get(fun_nano_map_t m, void *key, int *found) {
    struct fun_nano_map_s *nm = (struct fun_nano_map_s *)m;
    ptr_slot_t *s = ptr_find(&nm->ptr_map, key);
    if (s) {
        if (found) *found = 1;
        return (void *)s->val;
    }
    if (found) *found = 0;
    return NULL;
}

void *fun_nano_map_raw_remove(fun_nano_map_t m, void *key) {
    struct fun_nano_map_s *nm = (struct fun_nano_map_s *)m;
    ptr_map_t *pm = &nm->ptr_map;

    for (uint32_t i = 0; i < pm->count; ++i) {
        if (pm->slots[i].key == key) {
            void *v = (void *)pm->slots[i].val;
            /* swap with last（O(1) 删除，不收缩） */
            pm->slots[i] = pm->slots[pm->count - 1];
            pm->count--;
            return v;
        }
    }
    return NULL;
}

/* ---- String API（拷贝语义，自持 Key 内容） ---- */

void fun_nano_map_put(fun_nano_map_t m, char *key, int key_len, void *val) {
    struct fun_nano_map_s *nm = (struct fun_nano_map_s *)m;
    str_map_t *sm = &nm->str_map;
    uint32_t len = (uint32_t)key_len;
    uint32_t hash = str_hash(key, len);

    /* 查重并更新 */
    str_slot_t *s = str_find(sm, key, len, hash);
    if (s) {
        s->val = (slot_val_t)val;
        return;
    }

    /* 新条目：确保容量 */
    if (str_ensure(sm) != 0) return;

    /* 存储字符串：短字符串内联，长字符串进池 */
    /* 注意：短字符串最多 sizeof(uintptr_t)-1 字节，
       留出1字节给最高位标记，避免覆盖字符串内容 */
    uintptr_t ref;
    if (len < sizeof(uintptr_t)) {
        /* 短字符串：内联到 uintptr_t，最高位置1标记 */
        ref = 0;
        memcpy(&ref, key, len);
        ref |= NM_SHORT_STR_BIT;
    } else {
        /* 长字符串（含刚好等于 sizeof(uintptr_t) 的情况）：追加到共享池 */
        uint32_t off = pool_push(&sm->pool, key, len);
        if (off == (uint32_t)-1) return;
        ref = off;  /* 最高位为0，表示池偏移 */
    }

    sm->slots[sm->count++] = (str_slot_t){hash, len, ref, (slot_val_t)val};
}

void *fun_nano_map_get(fun_nano_map_t m, char *key, int key_len, int *found) {
    struct fun_nano_map_s *nm = (struct fun_nano_map_s *)m;
    str_map_t *sm = &nm->str_map;
    uint32_t len = (uint32_t)key_len;
    uint32_t hash = str_hash(key, len);

    str_slot_t *s = str_find(sm, key, len, hash);
    if (s) {
        if (found) *found = 1;
        return (void *)s->val;
    }
    if (found) *found = 0;
    return NULL;
}

void *fun_nano_map_remove(fun_nano_map_t m, char *key, int key_len) {
    struct fun_nano_map_s *nm = (struct fun_nano_map_s *)m;
    str_map_t *sm = &nm->str_map;
    uint32_t len = (uint32_t)key_len;
    uint32_t hash = str_hash(key, len);

    for (uint32_t i = 0; i < sm->count; ++i) {
        str_slot_t *s = &sm->slots[i];
        if (s->hash != hash || s->len != len) continue;

        const char *stored =
            IS_SHORT_STR(s->ref) ? (const char *)&s->ref : sm->pool.buf + s->ref;
        if (memcmp(stored, key, len) == 0) {
            void *v = (void *)s->val;
            /* swap with last（O(1) 删除，不收缩） */
            sm->slots[i] = sm->slots[sm->count - 1];
            sm->count--;
            return v;
        }
    }
    return NULL;
}
