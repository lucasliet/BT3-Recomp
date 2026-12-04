/*
 * Small-block allocator in front of ps5-opengl's app_heap.c, which serves malloc from one locked libc
 * mspace and updates several atomic counters per call. A malloc/free pair costs ~170 ns on the
 * PS5 against ~7 ns for glibc (measured 2026-12-04 with ps5_alloc_probe.c), and the renderer's
 * per-frame hash maps and vectors made the frame census 20x and the frame epilogue 150x slower than
 * on Linux. Blocks up to kSmallMax bytes come from per-thread free lists carved out of one region
 * reserved at the first call; anything larger, any aligned request, and every block once the region
 * is full go to app_heap.c, whose entry points the staging renames ps5_app_heap_* (PS5_HEAP_FRONT_END
 * in scripts/ps5/native-app-stage.sh). free() tells the two apart by address, so pointers from
 * app_heap.c or from libc itself (strdup, asprintf) still free correctly.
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
    kCacheLimit = 512,
    kTransferBatch = 256,
};

typedef struct ps5_free_block {
    struct ps5_free_block *next;
} ps5_free_block;

typedef struct {
    ps5_free_block *head[kClasses];
    uint32_t count[kClasses];
} ps5_thread_cache;

typedef struct {
    pthread_mutex_t lock;
    ps5_free_block *head;
    uint32_t count;
} ps5_shared_list;

static pthread_once_t ps5_region_once = PTHREAD_ONCE_INIT;
static _Atomic(uint8_t *) ps5_region_published;
static uint8_t *ps5_region;
static atomic_uint ps5_next_span;
static uint8_t ps5_span_class[kSpans];
static ps5_shared_list ps5_shared[kClasses];
static _Thread_local ps5_thread_cache ps5_cache;

/** Reserves the region and prepares the shared lists; runs once. */
static void ps5_region_init(void) {
    for (int i = 0; i < kClasses; ++i) {
        pthread_mutex_init(&ps5_shared[i].lock, NULL);
    }
    uint8_t *raw = (uint8_t *)ps5_app_heap_malloc(kRegionBytes + kSpanBytes);
    if (raw == NULL) {
        return;
    }
    ps5_region = (uint8_t *)(((uintptr_t)raw + kSpanBytes - 1) & ~(uintptr_t)(kSpanBytes - 1));
    atomic_store_explicit(&ps5_region_published, ps5_region, memory_order_release);
}

/**
 * Tells whether a block belongs to the region. free() of a system block may run on a thread that
 * never went through ps5_region_init, so the region is read through the published atomic.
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
 * Moves up to kTransferBatch blocks from the shared list of `cls` into this thread's cache.
 * @param cls size class
 * @return nonzero when at least one block moved
 */
static int ps5_take_shared(unsigned cls) {
    ps5_shared_list *shared = &ps5_shared[cls];
    pthread_mutex_lock(&shared->lock);
    uint32_t moved = 0;
    while (shared->head != NULL && moved < kTransferBatch) {
        ps5_free_block *block = shared->head;
        shared->head = block->next;
        block->next = ps5_cache.head[cls];
        ps5_cache.head[cls] = block;
        ++moved;
    }
    shared->count -= moved;
    pthread_mutex_unlock(&shared->lock);
    ps5_cache.count[cls] += moved;
    return moved != 0;
}

/**
 * Hands kTransferBatch blocks of this thread's cache back to the shared list of `cls`.
 * @param cls size class
 */
static void ps5_give_shared(unsigned cls) {
    ps5_free_block *first = ps5_cache.head[cls];
    ps5_free_block *last = first;
    for (uint32_t i = 1; i < kTransferBatch; ++i) {
        last = last->next;
    }
    ps5_cache.head[cls] = last->next;
    ps5_cache.count[cls] -= kTransferBatch;
    ps5_shared_list *shared = &ps5_shared[cls];
    pthread_mutex_lock(&shared->lock);
    last->next = shared->head;
    shared->head = first;
    shared->count += kTransferBatch;
    pthread_mutex_unlock(&shared->lock);
}

/**
 * Claims a fresh span for `cls` and carves it into this thread's cache.
 * @param cls size class
 * @return nonzero when the region still had a span
 */
static int ps5_carve_span(unsigned cls) {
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
        block->next = ps5_cache.head[cls];
        ps5_cache.head[cls] = block;
    }
    ps5_cache.count[cls] += blocks;
    return 1;
}

/**
 * Pops a region block of class `cls`, refilling the cache when it is empty.
 * @param cls size class
 * @return the block, or NULL when the region is exhausted
 */
static void *ps5_small_alloc(unsigned cls) {
    if (ps5_cache.head[cls] == NULL && !ps5_take_shared(cls) && !ps5_carve_span(cls)) {
        return NULL;
    }
    ps5_free_block *block = ps5_cache.head[cls];
    ps5_cache.head[cls] = block->next;
    --ps5_cache.count[cls];
    return block;
}

/**
 * Pushes a region block back on this thread's cache, spilling a batch when the cache is full.
 * @param block a region block
 */
static void ps5_small_free(void *block) {
    const unsigned cls = ps5_class_of_block(block);
    ps5_free_block *node = (ps5_free_block *)block;
    node->next = ps5_cache.head[cls];
    ps5_cache.head[cls] = node;
    if (++ps5_cache.count[cls] > kCacheLimit) {
        ps5_give_shared(cls);
    }
}

void *__wrap_malloc(size_t size) {
    if (size <= kSmallMax) {
        pthread_once(&ps5_region_once, ps5_region_init);
        if (ps5_region != NULL) {
            void *block = ps5_small_alloc(ps5_class_of(size));
            if (block != NULL) {
                return block;
            }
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
