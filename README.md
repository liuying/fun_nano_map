# fun_nano_map

> 极致轻量的线程局部双容器 Map —— 纯 C99，零依赖，跨平台

## 版本

**v1.0.2** — Endian‑Safe + Zero‑Copy Lookup

## 特性

| 特性 | 说明 |
|------|------|
| **纯 C99** | 无第三方依赖，无编译器扩展 |
| **双容器** | Raw Pointer Key（零拷贝）+ String Key（自持拷贝） |
| **零拷贝查找** | 比较/查找时不拷贝字符串，仅保存时拷贝一次 |
| **字节序安全** | Marker 固定最高地址字节，与 key 内容物理隔离 |
| **内存极致节俭** | 无哈希表 overhead，无空桶浪费，线性扫描 O(n) |
| **栈上分配** | 提供 `FUN_NANO_MAP_STACK()` 宏，零 malloc 启动 |
| **字符串自持** | 短字符串内联（≤7B），长字符串共享池，无悬垂指针 |
| **clear 语义** | 彻底释放所有动态内存，回到初始零状态 |
| **跨平台** | x86 32/64, ARM 32/64, 龙芯（LoongArch/MIPS） |
| **线程私有** | 单线程访问，无锁开销 |

## 文件结构

```
fun_nano_map.h        # 头文件（公开 API + 宏）
fun_nano_map.c        # 实现（~300行）
fun_nano_map_test.c   # 测试程序（9 项测试）
Makefile              # 构建脚本（支持交叉编译）
README.md             # 本文档
LICENSE               # MIT License
CHANGELOG.md          # 版本记录
.gitignore
```

## 快速开始

### 编译测试

```bash
make test
```

### 编译静态库

```bash
make lib          # 产出 libfun_nano_map.a
make shared       # 产出 libfun_nano_map.so
```

### 交叉编译

```bash
make CC=loongarch64-linux-gnu-gcc    # 龙芯 LoongArch
make CC=mips64el-linux-gnuabi64-gcc  # 龙芯 MIPS
make CC=aarch64-linux-gnu-gcc        # ARM 64
make CC=arm-linux-gnueabihf-gcc      # ARM 32
```

## API 速查

```c
/* 生命周期 */
size_t           fun_nano_map_size(void);
void             fun_nano_map_init(fun_nano_map_t m);
void             fun_nano_map_clear(fun_nano_map_t m);

/* String Key（拷贝语义） */
void  fun_nano_map_put(fun_nano_map_t m, char *key, int key_len, void *val);
void *fun_nano_map_get(fun_nano_map_t m, char *key, int key_len, int *found);
void *fun_nano_map_remove(fun_nano_map_t m, char *key, int key_len);

/* Raw Pointer Key（零拷贝，地址比较） */
void  fun_nano_map_raw_put(fun_nano_map_t m, void *key, void *val);
void *fun_nano_map_raw_get(fun_nano_map_t m, void *key, int *found);
void *fun_nano_map_raw_remove(fun_nano_map_t m, void *key);

/* 便捷宏 */
FUN_NANO_MAP_STACK(var_name);       /* 栈上分配 + 初始化 */
FUN_NANO_MAP_STACK_DECL(var_name);  /* 栈上分配（延迟初始化） */
```

## 使用示例

```c
#include "fun_nano_map.h"
#include <pthread.h>

void *thread_worker(void *arg) {
    FUN_NANO_MAP_STACK(tls);

    /* Raw Pointer Key */
    fun_nano_map_raw_put(tls, arg, (void *)0x1234);

    /* String Key（内容自动拷贝） */
    fun_nano_map_put(tls, "status", 6, "running");

    /* 读取 */
    int found;
    void *val = fun_nano_map_raw_get(tls, arg, &found);
    val = fun_nano_map_get(tls, "status", 6, &found);

    /* 删除 */
    fun_nano_map_remove(tls, "status", 6);

    /* 线程结束前清理 */
    fun_nano_map_clear(tls);
    return NULL;
}
```

## 内存布局

### 短字符串编码（Endian‑Safe）

```
uintptr_t (8字节, 64-bit):

+--------+--------+--------+--------+--------+--------+--------+--------+
| key[0] | key[1] | key[2] | key[3] | key[4] | key[5] | key[6] | 0x80   |
+--------+--------+--------+--------+--------+--------+--------+--------+
  低地址 ←—————————————————————————————————————————————————————————— 高地址

Marker (0x80) 永远在最高地址字节，与 key 内容物理隔离。
```

### 条目大小

| 条目 | 32-bit | 64-bit |
|------|--------|--------|
| ptr_slot_t | 8 B | 16 B |
| str_slot_t | 16 B | 24 B |

## 设计哲学

1. **数量极少时用线性扫描替代哈希表** — 无空桶、无哈希计算、缓存友好
2. **查找零拷贝** — 比较时直接读 `uintptr_t` 对象表示，不构造临时缓冲区
3. **保存时一次拷贝** — 字符串内容仅在 `put` 时拷贝到内联槽或池
4. **字节序安全** — Marker 固定最高地址字节，与 CPU 端序无关
5. **字符串自持** — 绝不依赖外部指针生命周期
6. **clear = 彻底释放** — 线程归还池时可完全归还内存

## 许可证

MIT License

## 作者

fun_nano_map — Designed for fun, built for nano.
