/* ============================================================
 * fun_nano_map.c v1.0.2
 * Endian-Safe + Zero-Copy Lookup
 *
 * 编译：gcc -O2 -std=c99 -Wall -Wextra -Wpedantic -c fun_nano_map.c
 * 跨平台：x86 32/64, ARM 32/64, 龙芯（LoongArch/MIPS）
 * ============================================================ */

#include "fun_nano_map.h"
#include <string.h>
#include <stdlib.h>

/* ============================================================
 * 内部常量
 * ============================================================ */
#define NM_MIN_CAP       4
#define NM_POOL_INIT     32
#define NM_SHORT_MAX     ((int)(sizeof(uintptr_t) - 1))
#define NM_MARKER_VAL     ((unsigned char)0x80)
#define NM_MARKER_OFF     ((int)(sizeof(uintptr_t) - 1))

/* 判断 ref 是否为短字符串（读最高地址字节） */
#define IS_SHORT_REF(r) \
    (((const unsigned char *)&(r))[NM_MARKER_OFF] == NM_MARKER_VAL)

typedef uintptr_t slot_val_t;

/* ============================================================
 * 字符串池（长字符串）
 * ============================================================ */
typedef struct {
    char     *buf;
    uint32_t  used;
    uint32_t  cap;
} str_pool_t;

static uint32_t str_hash(const char *s, uint32_t len) {
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < len; ++i) {
        h ^= (uint8_t)s[i];
        h *= 16777619u;
    }
    return h;
}

static uint32_t pool_push(str_pool_t *p, const char *s, uint32_t len) {
    if (!p->buf) {
        p->cap = NM_POOL_INIT;
        p->buf = malloc(p->cap);
        if (!p->buf) return (uint32_t)-1;
    }
    if (p->used + len > p->cap) {
        uint32_t nc = p->cap * 2;
        while (nc < p->used + len) nc *= 2;
        char *nb = realloc(p->buf, nc);
        if (!nb) return (uint32_t)-1;
        p->buf = nb;
        p->cap = nc;
    }
    uint32_t off = p->used;
    memcpy(p->buf + off, s, len);
    p->used += len;
    return off;
}

static void pool_free(str_pool_t *p) {
    free(p->buf);
    p->buf = NULL;
    p->used = 0;
    p->cap = 0;
}

/* ============================================================
 * 短字符串编解码（唯一拷贝点在 make_short_ref）
 * ============================================================ */

/* 保存时：构造短字符串 ref（唯一需要拷贝的地方） */
static uintptr_t make_short_ref(const char *key, uint32_t len) {
    uintptr_t ref = 0;
    unsigned char *dst = (unsigned char *)&ref;
    for (uint32_t i = 0; i < len; ++i) {
        dst[i] = (unsigned char)key[i];
    }
    dst[NM_MARKER_OFF] = NM_MARKER_VAL;  /* marker 在最高地址字节 */
    return ref;
}

/* 比较时：直接读 ref 内容，零拷贝 */
static int short_ref_equals(uintptr_t ref, const char *key, uint32_t len) {
    const unsigned char *p = (const unsigned char *)&ref;
    for (uint32_t i = 0; i < len; ++i) {
        if (p[i] != (unsigned char)key[i]) return 0;
    }
    return 1;
}

/* ============================================================
 * 字符串槽
 * ============================================================ */
typedef struct {
    uint32_t   hash;
    uint32_t   len;
    uintptr_t  ref;       /* short: marker字节 + 内容; long: 池偏移 */
    slot_val_t val;
} str_slot_t;

typedef struct {
    str_slot_t *slots;
    str_pool_t  pool;
    uint32_t    count;
    uint32_t    cap;
} str_map_t;

/* 查找（零拷贝比较） */
static str_slot_t *str_find(str_map_t *m, const char *key, uint32_t len, uint32_t hash) {
    for (uint32_t i = 0; i < m->count; ++i) {
        str_slot_t *s = &m->slots[i];
        if (s->hash != hash || s->len != len) continue;

        if (IS_SHORT_REF(s->ref)) {
            /* 短字符串：直接比较 ref 内容，零拷贝 */
            if (short_ref_equals(s->ref, key, len)) return s;
        } else {
            /* 长字符串：池内比较 */
            if (memcmp(m->pool.buf + s->ref, key, len) == 0) return s;
        }
    }
    return NULL;
}

static int str_ensure(str_map_t *m) {
    if (m->count < m->cap) return 0;
    uint32_t nc = m->cap ? m->cap * 2 : NM_MIN_CAP;
    str_slot_t *ns = realloc(m->slots, nc * sizeof(*ns));
    if (!ns) return -1;
    m->slots = ns;
    m->cap = nc;
    return 0;
}

/* ============================================================
 * Raw Pointer 槽
 * ============================================================ */
typedef struct {
    void      *key;
    slot_val_t val;
} ptr_slot_t;

typedef struct {
    ptr_slot_t *slots;
    uint32_t    count;
    uint32_t    cap;
} ptr_map_t;

static ptr_slot_t *ptr_find(ptr_map_t *m, void *key) {
    for (uint32_t i = 0; i < m->count; ++i)
        if (m->slots[i].key == key) return &m->slots[i];
    return NULL;
}

static int ptr_ensure(ptr_map_t *m) {
    if (m->count < m->cap) return 0;
    uint32_t nc = m->cap ? m->cap * 2 : NM_MIN_CAP;
    ptr_slot_t *ns = realloc(m->slots, nc * sizeof(*ns));
    if (!ns) return -1;
    m->slots = ns;
    m->cap = nc;
    return 0;
}

/* ============================================================
 * 不透明结构
 * ============================================================ */
struct fun_nano_map_s {
    ptr_map_t ptr_map;
    str_map_t str_map;
};

/* ============================================================
 * 对外 API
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
    nm->ptr_map = (ptr_map_t){0};
    nm->str_map = (str_map_t){0};
}

/* ---- Raw Pointer ---- */
void fun_nano_map_raw_put(fun_nano_map_t m, void *key, void *val) {
    struct fun_nano_map_s *nm = (struct fun_nano_map_s *)m;
    ptr_map_t *pm = &nm->ptr_map;
    ptr_slot_t *s = ptr_find(pm, key);
    if (s) { s->val = (slot_val_t)val; return; }
    if (ptr_ensure(pm) != 0) return;
    pm->slots[pm->count++] = (ptr_slot_t){key, (slot_val_t)val};
}

void *fun_nano_map_raw_get(fun_nano_map_t m, void *key, int *found) {
    struct fun_nano_map_s *nm = (struct fun_nano_map_s *)m;
    ptr_slot_t *s = ptr_find(&nm->ptr_map, key);
    if (s) { if (found) *found = 1; return (void *)s->val; }
    if (found) *found = 0;
    return NULL;
}

void *fun_nano_map_raw_remove(fun_nano_map_t m, void *key) {
    struct fun_nano_map_s *nm = (struct fun_nano_map_s *)m;
    ptr_map_t *pm = &nm->ptr_map;
    for (uint32_t i = 0; i < pm->count; ++i) {
        if (pm->slots[i].key == key) {
            void *v = (void *)pm->slots[i].val;
            pm->slots[i] = pm->slots[pm->count - 1];
            pm->count--;
            return v;
        }
    }
    return NULL;
}

/* ---- String Key ---- */
void fun_nano_map_put(fun_nano_map_t m, char *key, int key_len, void *val) {
    struct fun_nano_map_s *nm = (struct fun_nano_map_s *)m;
    str_map_t *sm = &nm->str_map;
    uint32_t len = (uint32_t)key_len;
    uint32_t hash = str_hash(key, len);

    /* 查找已有（零拷贝比较） */
    str_slot_t *s = str_find(sm, key, len, hash);
    if (s) { s->val = (slot_val_t)val; return; }

    /* 新条目 */
    if (str_ensure(sm) != 0) return;

    uintptr_t ref;
    if ((int)len <= NM_SHORT_MAX) {
        ref = make_short_ref(key, len);    /* ← 唯一拷贝点 */
    } else {
        uint32_t off = pool_push(&sm->pool, key, len);
        if (off == (uint32_t)-1) return;
        ref = (uintptr_t)off;
    }
    sm->slots[sm->count++] = (str_slot_t){hash, len, ref, (slot_val_t)val};
}

void *fun_nano_map_get(fun_nano_map_t m, char *key, int key_len, int *found) {
    struct fun_nano_map_s *nm = (struct fun_nano_map_s *)m;
    str_map_t *sm = &nm->str_map;
    uint32_t len = (uint32_t)key_len;
    uint32_t hash = str_hash(key, len);

    str_slot_t *s = str_find(sm, key, len, hash);
    if (s) { if (found) *found = 1; return (void *)s->val; }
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

        int match;
        if (IS_SHORT_REF(s->ref)) {
            match = short_ref_equals(s->ref, key, len);
        } else {
            match = (memcmp(sm->pool.buf + s->ref, key, len) == 0);
        }

        if (match) {
            void *v = (void *)s->val;
            sm->slots[i] = sm->slots[sm->count - 1];
            sm->count--;
            return v;
        }
    }
    return NULL;
}
