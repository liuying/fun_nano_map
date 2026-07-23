#ifndef FUN_NANO_MAP_H
#define FUN_NANO_MAP_H

#include <stdint.h>
#include <stddef.h>

/* ============================================================
 * fun_nano_map - 极致轻量的线程局部双容器 Map
 *
 * 特性：
 *   - 纯 C99，无第三方依赖
 *   - 双容器：Raw Pointer Key（零拷贝）+ String Key（自持拷贝）
 *   - 内存极致节俭：无哈希表 overhead，无空桶浪费
 *   - 支持栈上分配（FUN_NANO_MAP_STACK 宏）
 *   - 跨平台：x86 32/64, ARM 32/64, 龙芯（LoongArch/MIPS）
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
 *       fun_nano_map_clear(map);  // 线程退出前清理
 *   }
 * ============================================================ */

/* 不透明指针，用于函数参数传递 */
typedef struct fun_nano_map_s *fun_nano_map_t;

#ifdef __cplusplus
extern "C" {
#endif

/* === 生命周期 === */

/* 返回 fun_nano_map_s 结构体占用的字节数（用于栈/池分配） */
size_t fun_nano_map_size(void);

/* 初始化（仅清零，不分配动态内存） */
void fun_nano_map_init(fun_nano_map_t m);

/* 彻底清空并释放所有动态内存（map 本身不被 free） */
void fun_nano_map_clear(fun_nano_map_t m);

/* === 字符串 Key（拷贝语义，key_len 不含 \0） === */

void  fun_nano_map_put(fun_nano_map_t m, char *key, int key_len, void *val);
void *fun_nano_map_get(fun_nano_map_t m, char *key, int key_len, int *found);
void *fun_nano_map_remove(fun_nano_map_t m, char *key, int key_len);

/* === Raw Pointer Key（地址比较，零拷贝） === */

void  fun_nano_map_raw_put(fun_nano_map_t m, void *key, void *val);
void *fun_nano_map_raw_get(fun_nano_map_t m, void *key, int *found);
void *fun_nano_map_raw_remove(fun_nano_map_t m, void *key);

/* === 便捷宏 === */

/**
 * 在栈上分配并初始化一个 fun_nano_map_t。
 * 用法：
 *   FUN_NANO_MAP_STACK(my_map);
 *   fun_nano_map_put(my_map, "k", 1, v);
 */
#define FUN_NANO_MAP_STACK(var_name) \
    char var_name##_storage[fun_nano_map_size()]; \
    fun_nano_map_t var_name = (fun_nano_map_t)var_name##_storage; \
    fun_nano_map_init(var_name)

/**
 * 在栈上分配一个 fun_nano_map_t，但不初始化。
 * 适用于需要延迟初始化的场景。
 */
#define FUN_NANO_MAP_STACK_DECL(var_name) \
    char var_name##_storage[fun_nano_map_size()]; \
    fun_nano_map_t var_name = (fun_nano_map_t)var_name##_storage

#ifdef __cplusplus
}
#endif

#endif /* FUN_NANO_MAP_H */
