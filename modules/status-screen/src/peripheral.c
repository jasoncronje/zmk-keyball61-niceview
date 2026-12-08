/*
 * Left half (peripheral): tracks its battery, its link to the right half and
 * the right half's layer and held mods for layout_peripheral().
 */

#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/spinlock.h>
#include <zephyr/sys/atomic.h>

#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/split_peripheral_status_changed.h>
#include <zmk/split/bluetooth/peripheral.h>

#include "layout.h"
#include "status_screen.h"

// The right half's layer name, from layer_sync.c on the split link's thread
static struct k_spinlock layer_lock;
static char layer_name[9];
static bool layer_known;

// The right half's held mods, from mod_sync.c on the split link's thread
static atomic_t held_mods;

void status_screen_set_mods(uint8_t mods) {
    atomic_set(&held_mods, mods);
    status_screen_redraw();
}

void status_screen_set_layer_name(const char *name) {
    K_SPINLOCK(&layer_lock) {
        strncpy(layer_name, name, sizeof(layer_name) - 1);
        layer_known = true;
    }
    status_screen_redraw();
}

void status_screen_draw(void) {
    char layer[sizeof(layer_name)];
    bool known;
    K_SPINLOCK(&layer_lock) {
        strcpy(layer, layer_name);
        known = layer_known;
    }

    struct peripheral_status status = {
        .layer_name = known ? layer : NULL,
        .battery = status_screen_battery_level(),
        .charging = status_screen_charging(),
        .linked = zmk_split_bt_peripheral_is_connected(),
    };
    // A release sent while the link was down never arrives, so don't show stale mods
    status.mods = status.linked ? atomic_get(&held_mods) : 0;

    layout_peripheral(&status);
}

static int link_listener_cb(const zmk_event_t *eh) {
    if (!zmk_split_bt_peripheral_is_connected()) {
        atomic_set(&held_mods, 0);
    }
    status_screen_redraw();
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(status_screen_link, link_listener_cb);
ZMK_SUBSCRIPTION(status_screen_link, zmk_split_peripheral_status_changed);
