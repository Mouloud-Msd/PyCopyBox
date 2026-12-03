#include "history.h"

#include <stdlib.h>
#include <string.h>

void history_init(ClipboardHistory *h) {
    if (!h) {
        return;
    }
    memset(h, 0, sizeof(*h));
}

void history_free(ClipboardHistory *h) {
    if (!h) {
        return;
    }
    for (size_t i = 0; i < HISTORY_CAPACITY; i++) {
        free(h->items[i].data);
        h->items[i].data = NULL;
        h->items[i].len = 0;
    }
    h->count = 0;
    h->next_write_idx = 0;
    h->last_idx = 0;
}

bool history_add(ClipboardHistory *h, const char *data, size_t len) {
    if (!h || !data || len == 0 || len > HISTORY_MAX_ITEM_BYTES) {
        return false;
    }

    if (h->count > 0) {
        const ClipboardItem *last = &h->items[h->last_idx];
        if (last->len == len && memcmp(last->data, data, len) == 0) {
            return false;
        }
    }

    char *copy = malloc(len + 1);
    if (!copy) {
        return false;
    }
    memcpy(copy, data, len);
    copy[len] = '\0';

    size_t slot = h->next_write_idx;
    free(h->items[slot].data);
    h->items[slot].data = copy;
    h->items[slot].len = len;

    h->last_idx = slot;
    h->next_write_idx = (slot + 1) % HISTORY_CAPACITY;
    if (h->count < HISTORY_CAPACITY) {
        h->count++;
    }
    return true;
}

const ClipboardItem *history_get(const ClipboardHistory *h, size_t slot_index) {
    if (!h || h->count == 0) {
        return NULL;
    }
    if (slot_index >= h->count) {
        slot_index = h->count - 1;
    }
    return &h->items[slot_index];
}
