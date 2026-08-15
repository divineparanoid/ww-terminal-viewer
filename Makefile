.RECIPEPREFIX := >

CC       ?= gcc
TARGET   := ww
SRC      := main.c
BUILD    := build

CFLAGS_COMMON := -std=c11 -Wall -Wextra -Wpedantic -D_GNU_SOURCE
DEPFLAGS      := -MMD -MP

CFLAGS_RELEASE := $(CFLAGS_COMMON) -O2
CFLAGS_DEBUG   := $(CFLAGS_COMMON) -g -O0
CFLAGS_ASAN    := $(CFLAGS_COMMON) -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer
CFLAGS_UBSAN   := $(CFLAGS_COMMON) -g -O1 -fsanitize=undefined

LDFLAGS_RELEASE :=
LDFLAGS_DEBUG   :=
LDFLAGS_ASAN    := -fsanitize=address,undefined
LDFLAGS_UBSAN   := -fsanitize=undefined

OBJDIR_RELEASE := $(BUILD)/release
OBJDIR_DEBUG   := $(BUILD)/debug
OBJDIR_ASAN    := $(BUILD)/asan
OBJDIR_UBSAN   := $(BUILD)/ubsan

RELEASE_OBJ := $(SRC:%.c=$(OBJDIR_RELEASE)/%.o)
DEBUG_OBJ   := $(SRC:%.c=$(OBJDIR_DEBUG)/%.o)
ASAN_OBJ    := $(SRC:%.c=$(OBJDIR_ASAN)/%.o)
UBSAN_OBJ   := $(SRC:%.c=$(OBJDIR_UBSAN)/%.o)

RELEASE_BIN := $(TARGET)
DEBUG_BIN   := $(OBJDIR_DEBUG)/$(TARGET)
ASAN_BIN    := $(OBJDIR_ASAN)/$(TARGET)
UBSAN_BIN   := $(OBJDIR_UBSAN)/$(TARGET)

ALL_DEPS := $(RELEASE_OBJ:.o=.d) $(DEBUG_OBJ:.o=.d) $(ASAN_OBJ:.o=.d) $(UBSAN_OBJ:.o=.d)

.PHONY: all release debug asan ubsan run test valgrind clean help

all: release

release: $(RELEASE_BIN)
debug: $(DEBUG_BIN)
asan: $(ASAN_BIN)
ubsan: $(UBSAN_BIN)

define build_recipe
$1:
> $(CC) $(LDFLAGS$4) -o $$@ $$^
endef

$(RELEASE_BIN): $(RELEASE_OBJ)
> $(CC) $(LDFLAGS_RELEASE) -o $@ $^

$(DEBUG_BIN): $(DEBUG_OBJ)
> $(CC) $(LDFLAGS_DEBUG) -o $@ $^

$(ASAN_BIN): $(ASAN_OBJ)
> $(CC) $(LDFLAGS_ASAN) -o $@ $^

$(UBSAN_BIN): $(UBSAN_OBJ)
> $(CC) $(LDFLAGS_UBSAN) -o $@ $^

$(OBJDIR_RELEASE)/%.o: %.c | $(OBJDIR_RELEASE)
> $(CC) $(CFLAGS_RELEASE) $(DEPFLAGS) -c $< -o $@

$(OBJDIR_DEBUG)/%.o: %.c | $(OBJDIR_DEBUG)
> $(CC) $(CFLAGS_DEBUG) $(DEPFLAGS) -c $< -o $@

$(OBJDIR_ASAN)/%.o: %.c | $(OBJDIR_ASAN)
> $(CC) $(CFLAGS_ASAN) $(DEPFLAGS) -c $< -o $@

$(OBJDIR_UBSAN)/%.o: %.c | $(OBJDIR_UBSAN)
> $(CC) $(CFLAGS_UBSAN) $(DEPFLAGS) -c $< -o $@

$(OBJDIR_RELEASE) $(OBJDIR_DEBUG) $(OBJDIR_ASAN) $(OBJDIR_UBSAN):
> mkdir -p $@

-include $(ALL_DEPS)

run: release
> ./$(RELEASE_BIN)

test: release
> ./$(RELEASE_BIN) Makefile
> ./$(RELEASE_BIN) < Makefile > /dev/null
> @if ./$(RELEASE_BIN) nonexistent-file-12345 2>/dev/null; then \
>   echo "FAIL: program should return non-zero exit code"; \
>   exit 1; \
> else \
>   echo "OK: basic test passed"; \
> fi

valgrind: debug
> valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./$(DEBUG_BIN) Makefile

clean:
> rm -rf $(BUILD) $(RELEASE_BIN)

help:
> @echo "make            - build release"
> @echo "make release    - build release"
> @echo "make debug      - build debug"
> @echo "make asan       - build with AddressSanitizer + UBSan"
> @echo "make ubsan      - build with UBSan"
> @echo "make run        - build and run"
> @echo "make test       - run basic tests"
> @echo "make valgrind   - run debug build under Valgrind"
> @echo "make clean      - remove build artifacts"
