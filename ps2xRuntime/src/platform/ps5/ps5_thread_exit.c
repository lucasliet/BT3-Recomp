/*
 * thread_local destructors for the PS5 title. The toolchain emulates TLS (compiler-rt emutls), which
 * frees a thread's TLS block from a pthread key destructor; ps5-opengl's __cxa_thread_atexit_impl
 * runs the C++ destructors from another key. The console ran the emutls one first, so the first guest
 * thread to exit destroyed a std::unordered_map living in freed memory and crashed inside the heap
 * (SIGSEGV in sceLibcMspaceFree). The link wraps __cxa_thread_atexit_impl (PS5_EXTRA_WRAPS in
 * cmake/ps5/PS5Runtime.cmake) so the destructors are kept here and run by ps5_thread_stack.c when the
 * thread's start routine returns, while the TLS block is still alive. A thread that leaves through
 * pthread_exit skips them: its thread_local objects leak instead of being destroyed after the free.
 */
#ifdef __PS5__

#include <pthread.h>
#include <stdlib.h>

#include "ps5_thread_exit.h"

struct ps5_thread_local_destructor {
    void (*function)(void *);
    void *object;
    struct ps5_thread_local_destructor *next;
};

static pthread_key_t destructor_list_key;
static pthread_once_t destructor_list_once = PTHREAD_ONCE_INIT;
static int destructor_list_key_error;

/**
 * Creates the key holding each thread's destructor list. It has no key destructor on purpose: see
 * the note at the top of the file.
 */
static void create_destructor_list_key(void) {
    destructor_list_key_error = pthread_key_create(&destructor_list_key, NULL);
}

/**
 * Registers the destructor of a thread_local object of the calling thread (the libc++abi hook
 * behind __cxa_thread_atexit).
 * @param function the destructor
 * @param object the object it destroys
 * @param dso_handle unused: the title never unloads its executable
 * @return 0 on success, -1 when the destructor could not be recorded
 */
int __wrap___cxa_thread_atexit_impl(void (*function)(void *), void *object, void *dso_handle) {
    (void)dso_handle;
    pthread_once(&destructor_list_once, create_destructor_list_key);
    if (destructor_list_key_error != 0) {
        return -1;
    }
    struct ps5_thread_local_destructor *entry = malloc(sizeof(*entry));
    if (entry == NULL) {
        return -1;
    }
    entry->function = function;
    entry->object = object;
    entry->next = pthread_getspecific(destructor_list_key);
    if (pthread_setspecific(destructor_list_key, entry) != 0) {
        free(entry);
        return -1;
    }
    return 0;
}

/**
 * Runs the calling thread's thread_local destructors, newest first, including the ones registered
 * while the others run.
 */
void ps5_thread_local_destructors_run(void) {
    pthread_once(&destructor_list_once, create_destructor_list_key);
    if (destructor_list_key_error != 0) {
        return;
    }
    struct ps5_thread_local_destructor *entry;
    while ((entry = pthread_getspecific(destructor_list_key)) != NULL) {
        pthread_setspecific(destructor_list_key, entry->next);
        entry->function(entry->object);
        free(entry);
    }
}

#endif
