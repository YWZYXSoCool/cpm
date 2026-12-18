#ifndef CTUFF_CLEANUP_H
#define CTUFF_CLEANUP_H

#include <stdlib.h>

#define DEFINE_CLEANUP(name)                                                   \
    static inline void ctuff_##name##_cleanup(void *ptr)

#define CLEANUP(fn) __attribute__((cleanup(fn)))
#define AUTO(name) CLEANUP(ctuff_##name##_cleanup)
#define AUTO_FREE CLEANUP(cleanup_free)

static inline void cleanup_free(void *ptr) {
    free(*(void **)ptr);
}

#endif
