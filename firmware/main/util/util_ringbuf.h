#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/* Single-producer single-consumer lock-free ring buffer for fixed-size
 * records. Capacity must be a power of two. */

typedef struct {
    uint8_t     *buf;
    size_t       rec_size;
    size_t       capacity;   /* power of two, in records */
    size_t       mask;
    volatile size_t head;    /* producer writes; producer-only increments */
    volatile size_t tail;    /* consumer reads;  consumer-only increments */
} ringbuf_t;

/* Initialize with externally-owned storage (capacity must be a power of 2). */
bool ringbuf_init(ringbuf_t *rb, void *storage, size_t rec_size, size_t capacity_pow2);

/* Producer: push one record. Returns false if full (drops the record). */
bool ringbuf_push(ringbuf_t *rb, const void *rec);

/* Consumer: pop one record. Returns false if empty. */
bool ringbuf_pop(ringbuf_t *rb, void *rec_out);

/* Approximate count (producer/consumer may race; value is a hint). */
size_t ringbuf_count(const ringbuf_t *rb);
