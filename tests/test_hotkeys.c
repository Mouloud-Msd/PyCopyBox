#include "../src/hotkeys.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_hotkey_matching(void) {
    HotkeyManager hm;
    memset(&hm, 0, sizeof(hm));

    /* Simulate typical X11 keycodes (top row 10..18, keypad 87..95) */
    for (int i = 0; i < HISTORY_CAPACITY; i++) {
        hm.key_codes[i] = (KeyCode)(10 + i);
        hm.kp_codes[i] = (KeyCode)(87 + i);
    }

    XKeyEvent ev;
    memset(&ev, 0, sizeof(ev));

    /* Exact Ctrl+Alt+1 */
    ev.state = ControlMask | Mod1Mask;
    ev.keycode = 10;
    assert(hotkeys_match(&hm, &ev) == 0);

    /* Ctrl+Alt+9 with NumLock + CapsLock active */
    ev.state = ControlMask | Mod1Mask | Mod2Mask | LockMask;
    ev.keycode = 18;
    assert(hotkeys_match(&hm, &ev) == 8);

    /* Numpad Ctrl+Alt+KP_5 */
    ev.state = ControlMask | Mod1Mask | Mod2Mask;
    ev.keycode = 91;
    assert(hotkeys_match(&hm, &ev) == 4);

    /* Missing ControlMask -> must not match */
    ev.state = Mod1Mask;
    ev.keycode = 10;
    assert(hotkeys_match(&hm, &ev) == -1);

    /* Missing Mod1Mask -> must not match */
    ev.state = ControlMask;
    ev.keycode = 10;
    assert(hotkeys_match(&hm, &ev) == -1);

    /* Unmapped keycode -> must not match */
    ev.state = ControlMask | Mod1Mask;
    ev.keycode = 50;
    assert(hotkeys_match(&hm, &ev) == -1);

    printf("All hotkey tests passed!\n");
}

int main(void) {
    test_hotkey_matching();
    return 0;
}
