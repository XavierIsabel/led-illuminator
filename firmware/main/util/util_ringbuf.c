#include "util_ringbuf.h"
#include <string.h>

static bool is_pow2(size_t x) { return x && ((x & (x - 1)) == 0); }

bool ringbuf_init(ringbuf_t *rb, void *storage, size_t rec_size, size_t capacity_pow2)
{
    if (!rb || !storage || rec_size == 0 || !is_pow2(capacity_pow2)) return false;
    rb->buf      = (uint8_t *)storage;
    rb->rec_size = rec_size;
    rb->capacity = capacity_pow2;
    rb->mask     = capacity_pow2 - 1;
    rb->head     = 0;
    rb->tail     = 0;
    return true;
}

bool ringbuf_push(ringbuf_t *rb, const void *rec)
{
    size_t head = rb->head;
    size_t next = (head + 1) & rb->mask;
    if (next == rb->tail) return false;            /* full */
    memcpy(rb->buf + head * rb->rec_size, rec, rb->rec_size);
    __atomic_store_n(&rb->head, next, __ATOMIC_RELEASE);
    return true;
}

bool ringbuf_pop(ringbuf_t *rb, void *rec_out)
{
    size_t tail = rb->tail;
    if (tail == __atomic_load_n(&rb->head, __ATOMIC_ACQUIRE)) return false;  /* empty */
    memcpy(rec_out, rb->buf + tail * rb->rec_size, rb->rec_size);
    __atomic_store_n(&rb->tail, (tail + 1) & rb->mask, __ATOMIC_RELEASE);
    return true;
}

size_t ringbuf_count(const ringbuf_t *rb)
{
    size_t head = __atomic_load_n(&rb->head, __ATOMIC_ACQUIRE);
    size_t tail = __atomic_load_n(&rb->tail, __ATOMIC_ACQUIRE);
    return (head - tail) & rb->mask;
}
