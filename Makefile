CC := gcc
AS := gcc
ARCH := x86_64

CFLAGS := -std=c11 -Wall -Wextra -Wno-unused-parameter -ffreestanding \
          -fno-stack-protector -nostdinc -fno-builtin \
          -Iinclude -Iarch/$(ARCH)
ASFLAGS := -Iarch/$(ARCH) -Wa,--noexecstack

# gcc's own stddef.h / stdarg.h are freestanding-safe headers (no libc
# dependency) so we deliberately keep access to those two only.
CFLAGS += -isystem $(shell $(CC) -print-file-name=include)

SRC_C := $(wildcard src/*.c)
SRC_S := arch/$(ARCH)/crt1.S arch/$(ARCH)/setjmp.S arch/$(ARCH)/clone.S
OBJ := $(SRC_C:.c=.o) $(SRC_S:.S=.o)

CRT1_OBJ := arch/$(ARCH)/crt1.o

all: libc.a libc.so $(CRT1_OBJ)

libc.a: $(filter-out $(CRT1_OBJ),$(OBJ))
	ar rcs $@ $^

# NOTE: this produces a real ELF shared object other programs can link
# against (-shared -fPIC), but there is no ld.so dynamic loader in this
# tree yet -- so a binary linked against libc.so won't have its symbols
# resolved at process start on a system that doesn't already have a
# compatible loader. Treat this as "buildable," not "deployable," until
# ld.so exists.
libc.so: $(filter-out $(CRT1_OBJ),$(OBJ))
	$(CC) -shared -fPIC -nostdlib -Wl,--hash-style=sysv -o $@ $^

crt1.o: $(CRT1_OBJ)

%.o: %.c
	$(CC) $(CFLAGS) -fPIC -c -o $@ $<

%.o: %.S
	$(AS) $(ASFLAGS) -c -o $@ $<

clean:
	rm -f src/*.o arch/$(ARCH)/*.o libc.a libc.so

.PHONY: all clean
