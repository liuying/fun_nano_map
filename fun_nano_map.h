#ifndef FUN_NANO_MAP_H
#define FUN_NANO_MAP_H

#include <stdint.h>
#include <stddef.h>

/* ============================================================
 * fun_nano_map v1.0.2 - Endian-Safe + Zero-Copy Lookup
 *
 * 特性：
 *   - 纯 C99，无第三方依赖
 *   - 双容器：Raw Pointer Key（零拷贝）+ String Key（自持拷贝）
 *   - 短字符串内联（≤7B on 64-bit, ≤3B on 32-bit）
 *   - 长字符串共享池，无独立 malloc 头开销
 *   - 查找/比较全程零拷贝（仅保存时拷贝一次）
 *   - 字节序安全：不依赖 CPU 端序
 *   - 跨平台：x86 32/64, ARM 32/64, 龙芯
 *
 * 使用示例：
 *   void thread_func(void *arg) {
 *       FUN_NANO_MAP_STACK(map);
 *
 *       fun_nano_map_raw_put(map, arg, (void *)123);
 *       void *v = fun_nano_map_raw_get(map, arg, NULL);
 *
 *       fun_nano_map_put(map, "key", 3, "val");
 *       v = fun_nano_map_get(map, "key", 3, NULL);
 *
 *       fun_nano_map_clear(map);
 *   }
 * ============================================================ */

typedef struct fun_nano_map_s *fun_nano_map_t;

#ifdef __cplusplus
extern "C" {
#endif

/* === 生命周期 === */
size_t fun_nano_map_size(void);
void   fun_nano_map_init(fun_nano_map_t m);
void   fun_nano_map_clear(fun_nano_map_t m);

/* === String Key（拷贝语义，key_len 不含 \0） === */
void  fun_nano_map_put(fun_nano_map_t m, char *key, int key_len, void *val);
void *fun_nano_map_get(fun_nano_map_t m, char *key, int key_len, int *found);
void *fun_nano_map_remove(fun_nano_map_t m, char *key, int key_len);

/* === Raw Pointer Key（地址比较，零拷贝） === */
void  fun_nano_map_raw_put(fun_nano_map_t m, void *key, void *val);
void *fun_nano_map_raw_get(fun_nano_map_t m, void *key, int *found);
void *fun_nano_map_raw_remove(fun_nano_map_t m, void *key);

/* === 便捷宏 === */
#define FUN_NANO_MAP_STACK(var_name) \
    char var_name##_storage[fun_nano_map_size()]; \
    fun_nano_map_t var_name = (fun_nano_map_t)var_name##_storage; \
    fun_nano_map_init(var_name)

#define FUN_NANO_MAP_STACK_DECL(var_name) \
    char var_name##_storage[fun_nano_map_size()]; \
    fun_nano_map_t var_name = (fun_nano_map_t)var_name##_storage

#ifdef __cplusplus
}
#endif

#endif /* FUN_NANO_MAP_H */
