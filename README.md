# fun_nano_map

> 极致轻量的线程局部双容器 Map —— 纯 C99，零依赖，跨平台

## 特性

| 特性 | 说明 |
|------|------|
| **纯 C99** | 无第三方依赖，无编译器扩展 |
| **双容器** | Raw Pointer Key（零拷贝）+ String Key（自持拷贝） |
| **内存极致节俭** | 无哈希表 overhead，无空桶浪费，线性扫描 O(n) |
| **栈上分配** | 提供 `FUN_NANO_MAP_STACK()` 宏，零 malloc 启动 |
| **字符串自持** | 短字符串内联（≤8字节），长字符串共享池，无悬垂指针 |
| **clear 语义** | 彻底释放所有动态内存，回到初始零状态 |
| **跨平台** | x86 32/64, ARM 32/64, 龙芯 LoongArch/MIPS |
| **线程私有** | 单线程访问，无锁开销 |

## 文件结构

```
fun_nano_map.h        # 头文件（公开 API + 宏）
fun_nano_map.c        # 实现文件
fun_nano_map_test.c   # 测试程序（6 项测试）
Makefile              # 构建脚本（支持交叉编译）
README.md             # 本文档
```

## 快速开始

### 编译测试

```bash
make test
```

输出示例：
```
========================================
  fun_nano_map Test Suite
========================================

  [TEST] raw_basic ... PASS
  [TEST] str_basic ... PASS
  [TEST] clear_and_reuse ... PASS
  [TEST] size_and_heap_alloc ... PASS
  [TEST] int_key_via_pointer ... PASS
  [TEST] short_string_boundary ... PASS

========================================
  Result: 6 passed, 0 failed
========================================
```

### 编译静态库

```bash
make lib
# 产出：libfun_nano_map.a
```

### 交叉编译（龙芯 / ARM 示例）

```bash
# 龙芯 LoongArch 64-bit
make CC=loongarch64-linux-gnu-gcc

# 龙芯 MIPS 64-bit
make CC=mips64el-linux-gnuabi64-gcc

# ARM 64-bit
make CC=aarch64-linux-gnu-gcc

# ARM 32-bit
make CC=arm-linux-gnueabihf-gcc
```

## API 速查

### 生命周期

```c
size_t           fun_nano_map_size(void);              /* 返回结构体大小 */
void             fun_nano_map_init(fun_nano_map_t m);   /* 初始化（清零） */
void             fun_nano_map_clear(fun_nano_map_t m);   /* 清空 + 释放所有动态内存 */
```

### Raw Pointer Key（零拷贝，按地址比较）

```c
void  fun_nano_map_raw_put(fun_nano_map_t m, void *key, void *val);
void *fun_nano_map_raw_get(fun_nano_map_t m, void *key, int *found);
void *fun_nano_map_raw_remove(fun_nano_map_t m, void *key);
```

### String Key（拷贝语义，按内容比较）

```c
void  fun_nano_map_put(fun_nano_map_t m, char *key, int key_len, void *val);
void *fun_nano_map_get(fun_nano_map_t m, char *key, int key_len, int *found);
void *fun_nano_map_remove(fun_nano_map_t m, char *key, int key_len);
```

### 便捷宏

```c
FUN_NANO_MAP_STACK(var_name);        /* 栈上分配 + 初始化 */
FUN_NANO_MAP_STACK_DECL(var_name);   /* 栈上分配（延迟初始化） */
```

## 使用示例

### 栈上分配（推荐，线程私有场景）

```c
#include "fun_nano_map.h"
#include <pthread.h>

void *thread_worker(void *arg) {
    /* 一行搞定：栈上分配 + 初始化 */
    FUN_NANO_MAP_STACK(tls);

    /* Raw Pointer Key：用对象地址做 Key */
    fun_nano_map_raw_put(tls, arg, (void *)0x1234);

    /* String Key：字符串内容会被自动拷贝 */
    fun_nano_map_put(tls, "status", 6, "running");
    fun_nano_map_put(tls, "name", 4, "worker-1");

    /* 读取 */
    int found;
    void *val = fun_nano_map_raw_get(tls, arg, &found);
    if (found) {
        /* val == 0x1234 */
    }

    val = fun_nano_map_get(tls, "status", 6, &found);
    if (found) {
        /* val == "running" */
    }

    /* 删除 */
    fun_nano_map_remove(tls, "name", 4);

    /* 线程结束前彻底清理（释放所有动态内存） */
    fun_nano_map_clear(tls);

    return NULL;  /* tls 自动出栈，无需 free */
}

int main() {
    pthread_t t;
    int arg = 42;
    pthread_create(&t, NULL, thread_worker, &arg);
    pthread_join(t, NULL);
    return 0;
}
```

### 堆上分配（长生命周期场景）

```c
#include "fun_nano_map.h"
#include <stdlib.h>

int main() {
    /* 查询大小，按需分配 */
    fun_nano_map_t map = malloc(fun_nano_map_size());
    if (!map) return -1;

    fun_nano_map_init(map);

    /* ... 使用 ... */

    fun_nano_map_clear(map);  /* 释放内部动态内存 */
    free(map);                /* 释放 map 本身 */

    return 0;
}
```

### 整数 Key 模拟

```c
/* 把整数当作指针传入，适合枚举/ID 做 Key 的场景 */
fun_nano_map_raw_put(map, (void *)1001, some_value);
fun_nano_map_raw_put(map, (void *)1002, other_value);

void *v = fun_nano_map_raw_get(map, (void *)1001, NULL);
```

## 内存布局

### ptr_map 条目（高频路径）

| 字段 | 32-bit | 64-bit |
|------|--------|--------|
| `void *key` | 4 B | 8 B |
| `slot_val_t val` | 4 B | 8 B |
| **总计** | **8 B** | **16 B** |

无 padding，自然对齐。

### str_map 条目（低频路径）

| 字段 | 32-bit | 64-bit |
|------|--------|--------|
| `uint32_t hash` | 4 B | 4 B |
| `uint32_t len` | 4 B | 4 B |
| `uintptr_t ref` | 4 B | 8 B |
| `slot_val_t val` | 4 B | 8 B |
| **总计** | **16 B** | **24 B** |

### 最坏情况内存占用（20 个 ptr + 10 个 str，64-bit）

| 组件 | 内存 |
|------|------|
| ptr_map 数组 | 20 × 16 = 320 B |
| str_map 数组 | 10 × 24 = 240 B |
| 字符串池（10 × 100B 长串） | ~1000 B |
| **总计** | **~1560 B** |

> 如果字符串都是短标识（≤7 字节），字符串池内存为 0，总内存仅 **560 B**。

## 设计哲学

1. **数量极少时用线性扫描替代哈希表** —— 无空桶、无哈希计算、缓存友好
2. **字符串自持** —— 绝不依赖外部指针生命周期
3. **双容器分离** —— 数字/指针路径零开销，不受字符串逻辑干扰
4. **clear = 彻底释放** —— 线程归还池时可完全归还内存
5. **不透明 ABI** —— 内部结构可演进，用户代码无需重编译

## 许可证

MIT License —— 自由使用、修改、分发。

## 适用场景

- ✅ 线程局部存储（TLS）
- ✅ 小对象关联表（0~50 个条目）
- ✅ 嵌入式 / 资源受限环境
- ✅ 高频指针查表（对象注册、回调映射）
- ✅ 偶尔需要字符串 Key 的混合场景

## 不适用场景

- ❌ 大量数据（>1000 条）→ 请用 khash / uthash
- ❌ 多生产者/消费者 → 需要加锁或换成并发哈希表
- ❌ Key 是复杂结构体 → 需要自定义哈希 + 比较函数

## 作者

fun_nano_map - Designed for fun, built for nano.
