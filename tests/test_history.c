#include "../src/history.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_empty_history(void) {
    ClipboardHistory h;
    history_init(&h);

    assert(h.count == 0);
    assert(history_get(&h, 0) == NULL);
    assert(history_get(&h, 8) == NULL);

    /* Empty and oversized inputs must be rejected cleanly */
    assert(!history_add(&h, NULL, 5));
    assert(!history_add(&h, "abc", 0));
    assert(!history_add(&h, "abc", HISTORY_MAX_ITEM_BYTES + 1));
    assert(h.count == 0);

    history_free(&h);
}

static void test_add_dedup_and_clamp(void) {
    ClipboardHistory h;
    history_init(&h);

    assert(history_add(&h, "first", 5));
    assert(h.count == 1);

    /* Consecutive duplicate must be ignored */
    assert(!history_add(&h, "first", 5));
    assert(h.count == 1);

    assert(history_add(&h, "second", 6));
    assert(h.count == 2);

    /* Non-consecutive identical copy is allowed */
    assert(history_add(&h, "first", 5));
    assert(h.count == 3);

    const ClipboardItem *slot0 = history_get(&h, 0);
    const ClipboardItem *slot1 = history_get(&h, 1);
    const ClipboardItem *slot2 = history_get(&h, 2);
    const ClipboardItem *clamped = history_get(&h, 7);

    assert(slot0 && slot0->len == 5 && strcmp(slot0->data, "first") == 0);
    assert(slot1 && slot1->len == 6 && strcmp(slot1->data, "second") == 0);
    assert(slot2 && slot2->len == 5 && strcmp(slot2->data, "first") == 0);
    assert(clamped == slot2);

    history_free(&h);
}

static void test_circular_overwrite_and_utf8(void) {
    ClipboardHistory h;
    history_init(&h);

    char buf[32];
    for (int i = 1; i <= 9; i++) {
        int n = snprintf(buf, sizeof(buf), "item-%d", i);
        assert(history_add(&h, buf, (size_t)n));
    }
    assert(h.count == HISTORY_CAPACITY);

    /* 10th item overwrites slot 0 (1st item) */
    const char *utf8_tenth = "café-🚀-10";
    assert(history_add(&h, utf8_tenth, strlen(utf8_tenth)));
    assert(h.count == HISTORY_CAPACITY);

    const ClipboardItem *slot0 = history_get(&h, 0);
    const ClipboardItem *slot1 = history_get(&h, 1);
    const ClipboardItem *slot8 = history_get(&h, 8);
    assert(slot0 && strcmp(slot0->data, utf8_tenth) == 0);
    assert(slot1 && strcmp(slot1->data, "item-2") == 0);
    assert(slot8 && strcmp(slot8->data, "item-9") == 0);

    /* 11th item overwrites slot 1 (2nd item) */
    assert(history_add(&h, "item-11", 7));
    slot1 = history_get(&h, 1);
    assert(slot1 && strcmp(slot1->data, "item-11") == 0);

    history_free(&h);
    assert(h.count == 0);
    assert(history_get(&h, 0) == NULL);
}

int main(void) {
    test_empty_history();
    test_add_dedup_and_clamp();
    test_circular_overwrite_and_utf8();
    printf("All history tests passed!\n");
    return 0;
}
