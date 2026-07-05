# minilibc

A from-scratch C standard library for x86_64 Linux, built as a minimal
alternative to glibc/musl. Every syscall wrapper, the malloc, the printf
float formatter, and the threading primitives here are hand-written,
nothing is copied from an existing libc.

Static (`libc.a`) and shared (`libc.so`) builds both work. A working
`dlopen`/`dlsym` core can load and cross-link real `.so` files. See
**Scope and limitations** below for what's deliberately left out and why.

## Build

```
make            # builds libc.a and libc.so
make clean
```

Requires `gcc` and `ar`. Everything is compiled `-ffreestanding -nostdinc`
against this project's own headers only — no dependency on the host's
glibc/musl headers or libraries.

## Compiling a program against it

```
gcc -std=c11 -ffreestanding -fno-stack-protector -nostdinc -fno-builtin \
    -Iinclude -isystem $(gcc -print-file-name=include) \
    -nostdlib -static \
    arch/x86_64/crt1.o your_program.c libc.a \
    -o your_program
```

The `-isystem $(gcc -print-file-name=include)` picks up only the
compiler's own freestanding-safe headers (`stdarg.h`, `stddef.h`) — not
any part of the host's libc.

## What's here

| Area           | Files                                               | Notes                                                                                                                                               |
| -------------- | --------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------- |
| Syscall layer  | `arch/x86_64/syscall_arch.h`, `include/syscall.h`   | raw `syscall` inline asm + variadic dispatch macro                                                                                                  |
| Startup / exit | `arch/x86_64/crt1.S`, `src/start.c`, `src/exit.c`   | `_start` → `__libc_start_main` → `main` → `exit`; `atexit`                                                                                          |
| errno          | `src/errno.c`                                       | `__thread`-based, so this already assumes working TLS                                                                                               |
| malloc         | `src/malloc.c`                                      | one `mmap` region per allocation, no free-list/coalescing                                                                                           |
| string.h       | `src/string.c`                                      | full set, hand-written                                                                                                                              |
| stdio          | `src/stdio.c`                                       | buffered `FILE`, `stdin`/`stdout`/`stderr`; stderr unbuffered                                                                                       |
| printf family  | `src/printf.c`                                      | `%d %i %u %x %X %o %c %s %p %f %e %g %n`, verified byte-for-byte against glibc including rounding-carry and `%g` boundary edge cases                |
| stdlib.h       | `src/stdlib.c`                                      | `strtol`/`strtod`/`qsort`/`getenv`/`atexit`                                                                                                         |
| ctype.h        | `include/ctype.h`                                   | ASCII only, C-locale (see below)                                                                                                                    |
| setjmp/longjmp | `arch/x86_64/setjmp.S`                              | hand-written asm                                                                                                                                    |
| TLS + pthreads | `src/tls.c`, `arch/x86_64/clone.S`, `src/pthread.c` | real `PT_TLS`-based variant-II TLS, `clone(2)`-based thread creation, futex mutex/condvar, `pthread_exit` with return value                         |
| Sockets        | `src/socket.c`, `include/sys/socket.h`              | IPv4 + IPv6 raw syscall wrappers                                                                                                                    |
| Resolver       | `src/resolver.c`, `include/netdb.h`                 | `/etc/hosts` → `/etc/resolv.conf` → single UDP DNS query (A/AAAA), multi-nameserver retry, receive timeout                                          |
| Wide char      | `src/wchar.c`, `include/wchar.h`                    | UTF-8 ↔ UTF-32 conversion only                                                                                                                      |
| Dynamic loader | `src/dl.c`, `include/dl.h`                          | ELF64 `PT_LOAD`/`PT_DYNAMIC` parsing, RELA relocations, `DT_NEEDED` recursive loading, cross-module symbol resolution — exposed as `dlopen`/`dlsym` |

## Tests

`test/` has every program used to verify this library during
development, including the ones that caught real bugs:

- `hello.c` — malloc, strings, buffered file I/O, `qsort`, printf
- `edge.c` — float-formatting edge cases (rounding carries, negative
  zero, `%g` boundary), diffed byte-for-byte against glibc
- `threads.c`, `exittest.c` — pthread create/join/mutex/`pthread_exit`
  under real contention across 4 threads
- `resolve.c`, `resolve2.c`, `resolve3.c` — `/etc/hosts`, IPv4/IPv6
  literals (including `::` compression), graceful DNS failure
- `dltest.c` — `dlopen`s the project's own `libc.so`, calls `strlen`/
  `atoi`/`htons` through it
- `dlmulti/` — two independently-linked `.so` files with a real
  `DT_NEEDED` relocation between them, resolved cross-module

None of this is asserted from a spec — it's compiled and run, and where
possible (float formatting) diffed against a real glibc binary built
from the identical source.

## Two bugs worth knowing about

Found only by actually running things, not by reading the code:

1. **A pthread join race.** Joining originally waited on the kernel's
   `CLONE_CHILD_CLEARTID` futex-clear as the sole completion signal.
   That's ABI-legal but empirically dropped thread results under load.
   Replaced with an explicit release-store `done` flag the thread sets
   itself after writing its return value — a synchronization contract
   this code can fully reason about, rather than one resting on kernel
   timing behavior that couldn't be fully verified here.
2. **A missing `PROT_EXEC`.** The dynamic loader's `mmap` was
   `READ|WRITE` only; calling into loaded code faulted immediately.
   One-line fix, but the kind of bug that only shows up by actually
   calling the loaded function.

## Scope and limitations

Deliberate cuts, and the reasoning behind each:

- **Locale**: C/POSIX only, `setlocale()` to anything else is a no-op.
  This matches musl's actual behavior, not a corner cut relative to it.
- **Wide-char**: UTF-8 conversion only, no other multibyte encodings —
  consistent with dropping locale switching.
- **malloc**: one `mmap` per allocation, no bucketing/coalescing. Simple
  and correct; wasteful for many small allocations.
- **Resolver**: no NSS plugin architecture (glibc's own maintainers
  regret that design), no retry beyond the configured nameserver list,
  no TCP fallback on truncated UDP responses, no EDNS.
- **Dynamic loader**: implements the actual hard part — ELF parsing,
  relocation processing, `DT_NEEDED` resolution, cross-module symbol
  lookup — verified via `dlopen`/`dlsym`. It is **not** wired up as the
  kernel's `PT_INTERP` entry point. Doing that requires the loader
  itself to be a *self-relocating* standalone executable (fixing up its
  own position-independent relocations before it's safe to touch any
  global/static data) — the notoriously hard part of real `ld.so`
  implementations, and not something to get right unverified in an
  environment with no `gdb`/`strace` to debug a bootstrap crash.
- **No lazy PLT binding**: all relocations are resolved eagerly at
  load time.
- **No symbol versioning**.
- **Single translation unit's `.tdata`/`.tbss` assumed contiguous**
  per-process (fine for this project's own binaries; a general-purpose
  multi-module TLS story needs more bookkeeping).
