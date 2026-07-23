# Changelog

## v1.0.0 (2026-07-22)

### Features
- 初始发布
- 双容器设计：Raw Pointer Key（零拷贝）+ String Key（自持拷贝）
- 栈上分配支持（`FUN_NANO_MAP_STACK` 宏）
- `clear` 语义：彻底释放所有动态内存
- 短字符串内联优化（≤7字节 on 64-bit，≤3字节 on 32-bit）
- 长字符串共享池，避免独立 malloc 头开销

### Bug Fixes
- 修复短字符串刚好等于 `sizeof(uintptr_t)` 时标记位覆盖字符串内容的 Bug
  - 根因：最高位标记位与字符串最后一个字节冲突
  - 修复：短字符串最大安全长度改为 `sizeof(uintptr_t) - 1`

### Test
- 10 项测试用例全部通过
- 编译验证：`-O2 -std=c99 -Wall -Wextra -Wpedantic -Werror` 零警告
