#
# libppcemu - Top-level Makefile
# Copyright (C) 2026 Techflash
#

override SRC := init.c run.c idle.c mem.c decode.c state.c cache.c spr.c
override SRC += instr/arith.c instr/bitwise.c instr/branch.c instr/cache.c
override SRC += instr/cond.c instr/floating_point.c instr/loadstore.c
override SRC += instr/msr.c instr/paired_singles.c instr/segmentreg.c
override SRC += instr/spr.c

override OBJ := $(patsubst %.c,build/%.o,$(SRC))
override OUT_SO := bin/libppcemu.so
override OUT_ST := bin/libppcemu.a

CFLAGS ?= -Wall -Wextra -Wformat=2 -Wno-variadic-macros -Wno-format-nonliteral -Wno-psabi -std=gnu89 -pedantic -fno-permissive -g -O3 -flto=auto
override CFLAGS := $(CFLAGS) -fPIC -Iinclude

# GCC only: Clang warns on -fno-semantic-interposition, and GCC's -flto emits
# slim GIMPLE objects, which LLVM can't link against
ifneq ($(findstring gcc,$(shell $(CC) --version 2>/dev/null | head -n1 | tr A-Z a-z)),)
ifneq ($(findstring clang,$(shell $(CC) --version 2>/dev/null | tr A-Z a-z)),clang)
override CFLAGS += -fno-semantic-interposition -ffat-lto-objects
endif
endif

LDFLAGS ?= -flto=auto
DESTDIR ?= /

ASAN ?= 0
UBSAN ?= 0
override SANFLAGS :=
ifeq ($(ASAN),1)
override SANFLAGS += -fsanitize=address
endif
ifeq ($(UBSAN),1)
override SANFLAGS += -fsanitize=undefined -fno-sanitize-recover=undefined
endif
ifneq ($(strip $(SANFLAGS)),)
override CFLAGS += $(SANFLAGS) -fno-omit-frame-pointer
override LDFLAGS += $(SANFLAGS)
endif
# CHECKED=1 turns assume()s into real assert()s
CHECKED ?= 0
ifneq ($(strip $(SANFLAGS)),)
CHECKED := 1
endif
ifeq ($(CHECKED),1)
override CFLAGS += -DPPCEMU_CHECKED
endif
# LOG_MAX=ERROR|WARN|INFO|VERBOSE|DEBUG compiles out messages above that level
LOG_MAX ?=
ifneq ($(LOG_MAX),)
override CFLAGS += -DPPCEMU_LOG_MAX=PPCEMU_LOGLEVEL_$(LOG_MAX)
endif
export ASAN UBSAN

.PHONY: all clean install tests run_tests
all: $(OUT_SO) $(OUT_ST)

tests: $(OUT_ST)
	$(MAKE) -C tests all

run_tests: $(OUT_ST)
	$(MAKE) -C tests run

$(OUT_SO): $(OBJ)
	@mkdir -p $(@D)
	$(info $s  LD    $@)
	@$(CC) $(LDFLAGS) -shared $^ -o $@

$(OUT_ST): $(OBJ)
	@mkdir -p $(@D)
	$(info $s  AR    $@)
	@$(AR) cr $@ $^

build/%.o: src/%.c
	@mkdir -p $(@D)
	$(info $s  CC    $<)
	@$(CC) $(CFLAGS) -c $< -o $@

install: $(OUT_SO) $(OUT_ST)
	mkdir -p $(DESTDIR)/usr/lib
	install $(OUT_SO) $(DESTDIR)/usr/lib/libppcemu.so
	install $(OUT_ST) $(DESTDIR)/usr/lib/libppcemu.a
	install -d include/libppcemu $(DESTDIR)/usr/include/libppcemu

clean:
	rm -rf bin build
