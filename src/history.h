#ifndef PYCOPYBOX_HISTORY_H
#define PYCOPYBOX_HISTORY_H

#include <stdbool.h>
#include <stddef.h>

#define HISTORY_CAPACITY 9
#define HISTORY_MAX_ITEM_BYTES (16U * 1024U * 1024U)

typedef struct {
    char *data;
    size_t len;
} ClipboardItem;

typedef struct {
    ClipboardItem items[HISTORY_CAPACITY];
    size_t count;
    size_t next_write_idx;
    size_t last_idx;
} ClipboardHistory;

/** Initialize an empty clipboard history ring buffer. */
void history_init(ClipboardHistory *h);

/** Release all allocated items and reset the history state. */
void history_free(ClipboardHistory *h);

/**
 * Append a clipboard item to the circular buffer.
 * Returns true if stored, or false if empty, oversized, OOM, or identical to the last item.
 */
bool history_add(ClipboardHistory *h, const char *data, size_t len);

/**
 * Retrieve the item at 0-based slot_index (0..HISTORY_CAPACITY-1).
 * If history is non-empty and slot_index >= count, falls back to the last populated slot.
 * Returns NULL if the history is empty.
 */
const ClipboardItem *history_get(const ClipboardHistory *h, size_t slot_index);

#endif /* PYCOPYBOX_HISTORY_H */
