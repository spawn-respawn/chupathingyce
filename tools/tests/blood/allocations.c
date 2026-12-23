// Darwin dyld interposition for the benchmark's separate allocation pass.
#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/mman.h>

static _Atomic uint64_t calls;
uint64_t benchmark_allocation_count(void) { return calls; }
static void *count_malloc(size_t n) { ++calls; return malloc(n); }
static void *count_calloc(size_t n, size_t size) { ++calls; return calloc(n, size); }
static void *count_realloc(void *p, size_t n) { ++calls; return realloc(p, n); }
static void *count_mmap(void *p, size_t n, int prot, int flags, int fd, off_t offset)
{
    ++calls;
    return mmap(p, n, prot, flags, fd, offset);
}
__attribute__((used, section("__DATA,__interpose")))
static const struct { const void *replacement, *original; } hooks[] = {
    {count_malloc, malloc}, {count_calloc, calloc}, {count_realloc, realloc}, {count_mmap, mmap}
};
