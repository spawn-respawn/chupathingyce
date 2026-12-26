#ifndef MCC_SCRIPT_THREADS_H
#define MCC_SCRIPT_THREADS_H
#include <stdint.h>
/* Separate MCC thread storage; native thread datums and limits are unchanged.
 * Returns the start of the thread reservation, or NULL if it did not fit. */
void *mcc_script_threads_prepare(void);
void mcc_script_threads_dispose(void);
int mcc_script_threads_capture(void);
int mcc_script_threads_validate(void const *image, void const *current,
    uint32_t used, uint32_t capacity);
int mcc_script_threads_restore(void *image, uint32_t used, uint32_t capacity);
#endif
