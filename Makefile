# ============================================================
# fun_nano_map Makefile
#
# 目标：
#   make          - 编译静态库 libfun_nano_map.a + 测试程序
#   make test     - 编译并运行测试
#   make lib      - 仅编译静态库
#   make shared   - 编译共享库 libfun_nano_map.so
#   make clean    - 清理构建产物
#   make install  - 安装到 /usr/local (需要 sudo)
#
# 交叉编译示例：
#   make CC=arm-linux-gnueabihf-gcc        # ARM 32-bit
#   make CC=aarch64-linux-gnu-gcc          # ARM 64-bit
#   make CC=mips64el-linux-gnuabi64-gcc    # 龙芯 MIPS 64-bit
#   make CC=loongarch64-linux-gnu-gcc      # 龙芯 LoongArch 64-bit
# ============================================================

# 工具链
CC      ?= gcc
AR      ?= ar
RANLIB  ?= ranlib
RM      ?= rm -f

# 编译选项
CFLAGS  ?= -O2 -std=c99 -Wall -Wextra -Wpedantic -fPIC
LDFLAGS ?=

# 目标
LIB_NAME  := fun_nano_map
STATIC_LIB := lib$(LIB_NAME).a
SHARED_LIB := lib$(LIB_NAME).so
TEST_BIN   := $(LIB_NAME)_test

# 安装路径
PREFIX  ?= /usr/local
INC_DIR := $(PREFIX)/include
LIB_DIR := $(PREFIX)/lib

# 源文件
SRCS := fun_nano_map.c
HDRS := fun_nano_map.h
OBJS := $(SRCS:.c=.o)

# 默认目标
.PHONY: all test lib shared clean install uninstall

all: $(STATIC_LIB) $(TEST_BIN)

# ---- 静态库 ----
lib: $(STATIC_LIB)

$(STATIC_LIB): $(OBJS)
	$(AR) rcs $@ $^
	$(RANLIB) $@

# ---- 共享库 ----
shared: $(SHARED_LIB)

$(SHARED_LIB): $(OBJS)
	$(CC) -shared -o $@ $^ $(LDFLAGS)

# ---- 测试程序 ----
test: $(TEST_BIN)
	./$(TEST_BIN)

$(TEST_BIN): fun_nano_map_test.o $(STATIC_LIB)
	$(CC) $(CFLAGS) -o $@ fun_nano_map_test.o -L. -l$(LIB_NAME) $(LDFLAGS)

# ---- 对象文件 ----
%.o: %.c $(HDRS)
	$(CC) $(CFLAGS) -c $< -o $@

# ---- 清理 ----
clean:
	$(RM) $(OBJS) fun_nano_map_test.o
	$(RM) $(STATIC_LIB) $(SHARED_LIB) $(TEST_BIN)

# ---- 安装 ----
install: $(STATIC_LIB) $(SHARED_LIB)
	install -d $(INC_DIR) $(LIB_DIR)
	install -m 644 $(HDRS) $(INC_DIR)/
	install -m 644 $(STATIC_LIB) $(LIB_DIR)/
	install -m 755 $(SHARED_LIB) $(LIB_DIR)/
	ldconfig 2>/dev/null || true

uninstall:
	$(RM) $(INC_DIR)/fun_nano_map.h
	$(RM) $(LIB_DIR)/$(STATIC_LIB)
	$(RM) $(LIB_DIR)/$(SHARED_LIB)

# ---- 显示配置 ----
info:
	@echo "CC:      $(CC)"
	@echo "CFLAGS:  $(CFLAGS)"
	@echo "PREFIX:  $(PREFIX)"
	@echo "ARCH:    $(shell $(CC) -dumpmachine)"
