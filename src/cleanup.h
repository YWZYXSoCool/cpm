#ifndef CTUFF_CLEANUP_H
#define CTUFF_CLEANUP_H

#include <stdlib.h>

#define CLEANUP_NAME(name) ctuff_##name##_cleanup

#define DEFINE_CLEANUP(name) static inline void CLEANUP_NAME(name)(void *ptr)

#define CLEANUP(fn) __attribute__((cleanup(fn)))
#define AUTO(name) CLEANUP(CLEANUP_NAME(name))
#define AUTO_FREE CLEANUP(cleanup_free)

static inline void cleanup_free(void *ptr) {
    free(*(void **)ptr);
}

#endif
