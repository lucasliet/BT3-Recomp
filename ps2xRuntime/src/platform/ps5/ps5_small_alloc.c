/*
 * Small-block allocator in front of ps5-opengl's app_heap.c, which serves malloc from one locked libc
 * mspace and updates several atomic counters per call. A malloc/free pair costs ~170 ns on the
 * PS5 against ~7 ns for glibc (measured 2026-12-04 with ps5_alloc_probe.c), and the renderer's
 * per-frame hash maps and vectors made the frame census 20x and the frame epilogue 150x slower than
 * on Linux. Blocks up to kSmallMax bytes come from free lists carved out of one region reserved at
 * the first call; anything larger, any aligned request, and every block once the region is full go
 * to app_heap.c, whose entry points the staging renames ps5_app_heap_* (PS5_HEAP_FRONT_END in
 * scripts/ps5/native-app-stage.sh). free() tells the two apart by address, so pointers from
 * app_heap.c or from libc itself (strdup, asprintf) still free correctly.
 *
 * Nothing here may call into libc on the allocation path: a _Thread_local cache recursed until the
 * stack overflowed at boot (the console creates a thread's TLS block with malloc on first touch), and
 * FreeBSD mutexes and pthread_once allocate too. The caches are a fixed array picked by thread
 * identity and guarded by spinlocks; two threads that land on the same cache only serialize.
 */
#ifdef __PS5__

#include <errno.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

void *ps5_app_heap_malloc(size_t size);
void ps5_app_heap_free(void *block);
void *ps5_app_heap_calloc(size_t count, size_t size);
void *ps5_app_heap_realloc(void *block, size_t size);
size_t ps5_app_heap_malloc_usable_size(const void *block);

enum {
    kGranule = 16,
    kSmallMax = 1024,
    kClasses = kSmallMax / kGranule,
    kSpanShift = 16,
    kSpanBytes = 1 << kSpanShift,
    kRegionBytes = 128 << 20,
    kSpans = kRegionBytes / kSpanBytes,
    kCaches = 64,
    kCacheLimit = 512,
    kTransferBatch = 256,
};

enum { kRegionUnset = 0, kRegionBusy = 1, kRegionReady = 2, kRegionFailed = 3 };

typedef struct ps5_free_block {
    struct ps5_free_block *next;
} ps5_free_block;

typedef struct {
    atomic_flag lock;
    ps5_free_block *head[kClasses];
    uint32_t count[kClasses];
} ps5_block_cache;

typedef struct {
    atomic_flag lock;
    ps5_free_block *head;
} ps5_shared_list;

static atomic_int ps5_region_state;
static _Atomic(uint8_t *) ps5_region_published;
static uint8_t *ps5_region;
static atomic_uint ps5_next_span;
static uint8_t ps5_span_class[kSpans];
static ps5_shared_list ps5_shared[kClasses];
static ps5_block_cache ps5_caches[kCaches];

/**
 * Takes a spinlock.
 * @param lock the lock
 */
static inline void ps5_spin_lock(atomic_flag *lock) {
    while (atomic_flag_test_and_set_explicit(lock, memory_order_acquire)) {
        __builtin_ia32_pause();
    }
}

/**
 * Releases a spinlock.
 * @param lock the lock
 */
static inline void ps5_spin_unlock(atomic_flag *lock) {
    atomic_flag_clear_explicit(lock, memory_order_release);
}

/**
 * Reserves the region on the first call. Concurrent callers, and calls made while the region is
 * being reserved, are told it is not ready and use app_heap.c.
 * @return nonzero when the region is usable
 */
static int ps5_region_ready(void) {
    int state = atomic_load_explicit(&ps5_region_state, memory_order_acquire);
    if (state == kRegionReady) {
        return 1;
    }
    if (state != kRegionUnset ||
        !atomic_compare_exchange_strong_explicit(&ps5_region_state, &state, kRegionBusy, memory_order_acq_rel,
                                                 memory_order_acquire)) {
        return 0;
    }
    uint8_t *raw = (uint8_t *)ps5_app_heap_malloc(kRegionBytes + kSpanBytes);
    if (raw == NULL) {
        atomic_store_explicit(&ps5_region_state, kRegionFailed, memory_order_release);
        return 0;
    }
    ps5_region = (uint8_t *)(((uintptr_t)raw + kSpanBytes - 1) & ~(uintptr_t)(kSpanBytes - 1));
    atomic_store_explicit(&ps5_region_published, ps5_region, memory_order_release);
    atomic_store_explicit(&ps5_region_state, kRegionReady, memory_order_release);
    return 1;
}

/**
 * Tells whether a block belongs to the region.
 * @param block any pointer handed to free/realloc
 * @return nonzero for a region block
 */
static inline int ps5_in_region(const void *block) {
    const uint8_t *region = atomic_load_explicit(&ps5_region_published, memory_order_acquire);
    return region != NULL && (const uint8_t *)block >= region && (const uint8_t *)block < region + kRegionBytes;
}

/**
 * Size class of a request.
 * @param size requested bytes, at most kSmallMax
 * @return class index; class c holds blocks of (c + 1) * kGranule bytes
 */
static inline unsigned ps5_class_of(size_t size) {
    return size == 0 ? 0u : (unsigned)((size - 1) / kGranule);
}

/**
 * Size class of a region block, from the span it lives in.
 * @param block a region block
 * @return class index
 */
static inline unsigned ps5_class_of_block(const void *block) {
    return ps5_span_class[((const uint8_t *)block - ps5_region) >> kSpanShift];
}

/**
 * The cache of the calling thread, by thread identity.
 * @return the cache; lock it before use
 */
static inline ps5_block_cache *ps5_my_cache(void) {
    const uint64_t identity = (uint64_t)(uintptr_t)pthread_self();
    return &ps5_caches[(identity * 0x9E3779B97F4A7C15ull) >> 58];
}

/**
 * Moves up to kTransferBatch blocks of class `cls` from the shared list into `cache`.
 * @param cache a locked cache
 * @param cls size class
 * @return nonzero when at least one block moved
 */
static int ps5_take_shared(ps5_block_cache *cache, unsigned cls) {
    ps5_shared_list *shared = &ps5_shared[cls];
    uint32_t moved = 0;
    ps5_spin_lock(&shared->lock);
    while (shared->head != NULL && moved < kTransferBatch) {
        ps5_free_block *block = shared->head;
        shared->head = block->next;
        block->next = cache->head[cls];
        cache->head[cls] = block;
        ++moved;
    }
    ps5_spin_unlock(&shared->lock);
    cache->count[cls] += moved;
    return moved != 0;
}

/**
 * Hands kTransferBatch blocks of class `cls` from `cache` back to the shared list.
 * @param cache a locked cache holding more than kTransferBatch blocks of `cls`
 * @param cls size class
 */
static void ps5_give_shared(ps5_block_cache *cache, unsigned cls) {
    ps5_free_block *first = cache->head[cls];
    ps5_free_block *last = first;
    for (uint32_t i = 1; i < kTransferBatch; ++i) {
        last = last->next;
    }
    cache->head[cls] = last->next;
    cache->count[cls] -= kTransferBatch;
    ps5_shared_list *shared = &ps5_shared[cls];
    ps5_spin_lock(&shared->lock);
    last->next = shared->head;
    shared->head = first;
    ps5_spin_unlock(&shared->lock);
}

/**
 * Claims a fresh span for class `cls` and carves it into `cache`.
 * @param cache a locked cache
 * @param cls size class
 * @return nonzero when the region still had a span
 */
static int ps5_carve_span(ps5_block_cache *cache, unsigned cls) {
    const unsigned span = atomic_fetch_add_explicit(&ps5_next_span, 1u, memory_order_relaxed);
    if (span >= kSpans) {
        return 0;
    }
    ps5_span_class[span] = (uint8_t)cls;
    const size_t block_bytes = (size_t)(cls + 1) * kGranule;
    uint8_t *base = ps5_region + ((size_t)span << kSpanShift);
    const uint32_t blocks = (uint32_t)(kSpanBytes / block_bytes);
    for (uint32_t i = blocks; i-- > 0;) {
        ps5_free_block *block = (ps5_free_block *)(base + i * block_bytes);
        block->next = cache->head[cls];
        cache->head[cls] = block;
    }
    cache->count[cls] += blocks;
    return 1;
}

/**
 * Pops a region block of class `cls`, refilling the cache when it is empty.
 * @param cls size class
 * @return the block, or NULL when the region is exhausted
 */
static void *ps5_small_alloc(unsigned cls) {
    ps5_block_cache *cache = ps5_my_cache();
    ps5_spin_lock(&cache->lock);
    ps5_free_block *block = NULL;
    if (cache->head[cls] != NULL || ps5_take_shared(cache, cls) || ps5_carve_span(cache, cls)) {
        block = cache->head[cls];
        cache->head[cls] = block->next;
        --cache->count[cls];
    }
    ps5_spin_unlock(&cache->lock);
    return block;
}

/**
 * Pushes a region block back on the calling thread's cache, spilling a batch when it is full.
 * @param block a region block
 */
static void ps5_small_free(void *block) {
    const unsigned cls = ps5_class_of_block(block);
    ps5_free_block *node = (ps5_free_block *)block;
    ps5_block_cache *cache = ps5_my_cache();
    ps5_spin_lock(&cache->lock);
    node->next = cache->head[cls];
    cache->head[cls] = node;
    if (++cache->count[cls] > kCacheLimit) {
        ps5_give_shared(cache, cls);
    }
    ps5_spin_unlock(&cache->lock);
}

void *__wrap_malloc(size_t size) {
    if (size <= kSmallMax && ps5_region_ready()) {
        void *block = ps5_small_alloc(ps5_class_of(size));
        if (block != NULL) {
            return block;
        }
    }
    return ps5_app_heap_malloc(size);
}

void __wrap_free(void *block) {
    if (block == NULL) {
        return;
    }
    if (ps5_in_region(block)) {
        ps5_small_free(block);
        return;
    }
    ps5_app_heap_free(block);
}

void *__wrap_calloc(size_t count, size_t size) {
    if (size != 0 && count > SIZE_MAX / size) {
        errno = ENOMEM;
        return NULL;
    }
    const size_t total = count * size;
    if (total > kSmallMax) {
        return ps5_app_heap_calloc(count, size);
    }
    void *block = __wrap_malloc(total);
    if (block != NULL) {
        memset(block, 0, total);
    }
    return block;
}

void *__wrap_realloc(void *block, size_t size) {
    if (block == NULL) {
        return __wrap_malloc(size);
    }
    if (!ps5_in_region(block)) {
        return ps5_app_heap_realloc(block, size);
    }
    const size_t held = (size_t)(ps5_class_of_block(block) + 1) * kGranule;
    if (size <= held && size > held / 2) {
        return block;
    }
    void *moved = __wrap_malloc(size);
    if (moved == NULL) {
        return NULL;
    }
    memcpy(moved, block, size < held ? size : held);
    ps5_small_free(block);
    return moved;
}

size_t __wrap_malloc_usable_size(void *block) {
    if (block != NULL && ps5_in_region(block)) {
        return (size_t)(ps5_class_of_block(block) + 1) * kGranule;
    }
    return ps5_app_heap_malloc_usable_size(block);
}

#endif
