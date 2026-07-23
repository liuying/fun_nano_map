# Changelog

## v1.0.2 (2026-07-22) - Endian-Safe + Zero-Copy Final

### Performance
- ✅ 查找/比较路径**完全零拷贝**（无 memcpy，无临时缓冲区）
- ✅ 仅在 `put` 保存时拷贝字符串内容一次
- ✅ 短字符串比较改为逐字节直接读 `uintptr_t` 对象表示
- ✅ 编译器 `-O2` 下比较循环完全展开（≤7次）

### Bug Fixes
- ✅ **修复短字符串 marker 在 Big-Endian 上覆盖 key 内容**
  - 根因：`ref |= (1ULL << 63)` 在 BE 上修改的是最高地址字节，
    而 key 内容也存储在低地址方向，导致 marker 位置依赖 CPU 端序
  - 修复：marker 固定写在 `uintptr_t` 的**最高地址字节**
    （`buf[sizeof(uintptr_t)-1]`），与 key 内容**物理隔离**
- ✅ 所有字符串操作通过 `unsigned char *` 访问对象表示，
  符合 C99 6.2.6.1 严格别名规则

### Tests
- ✅ 新增 `endian_consistency` 测试：验证 marker 不破坏 key 内容
- ✅ 新增 `ref_stability` 测试：验证查找路径幂等性
- ✅ 9 项测试全部通过

## v1.0.1 (2026-07-22) - Byteorder Safety

### Bug Fixes
- 修复短字符串存储的字节序隐含依赖
- 改为逐字节拷贝，语义严格可移植

## v1.0.0 (2026-07-22) - Initial Release

### Features
- 双容器设计：Raw Pointer Key（零拷贝）+ String Key（自持拷贝）
- 栈上分配支持（`FUN_NANO_MAP_STACK` 宏）
- `clear` 语义：彻底释放所有动态内存
- 短字符串内联优化
- 长字符串共享池
- 纯 C99，无第三方依赖
