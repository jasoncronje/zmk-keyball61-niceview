/*
 * Shows the held modifiers on the left half too. When they change the right
 * half invokes the &modsync behavior with the STATUS_MOD_* bits as its param;
 * its global locality makes ZMK's split forward it to the left half, whose
 * status screen lights them. Works like layer_sync.c, which carries the layer
 * name and has no room left in its params. The right half sends it again after
 * each connection, since a left half that reconnects has missed the changes.
 */

#define DT_DRV_COMPAT zmk_behavior_mod_sync

#include <zephyr/bluetooth/conn.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>

#include <drivers/behavior.h>

#include <zmk/behavior.h>
#include <zmk/event_manager.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/events/position_state_changed.h>

#include "status_screen.h"

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

#define IS_CENTRAL (!IS_ENABLED(CONFIG_ZMK_SPLIT) || IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL))

static int on_keymap_binding_pressed(struct zmk_behavior_binding *binding,
                                     struct zmk_behavior_binding_event event) {
#if !IS_CENTRAL
    status_screen_set_mods(binding->param1);
#endif
    return ZMK_BEHAVIOR_OPAQUE;
}

static int on_keymap_binding_released(struct zmk_behavior_binding *binding,
                                      struct zmk_behavior_binding_event event) {
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api behavior_mod_sync_driver_api = {
    .binding_pressed = on_keymap_binding_pressed,
    .binding_released = on_keymap_binding_released,
    .locality = BEHAVIOR_LOCALITY_GLOBAL,
#if IS_ENABLED(CONFIG_ZMK_BEHAVIOR_METADATA)
    .get_parameter_metadata = zmk_behavior_get_empty_param_metadata,
#endif // IS_ENABLED(CONFIG_ZMK_BEHAVIOR_METADATA)
};

BEHAVIOR_DT_INST_DEFINE(0, NULL, NULL, NULL, NULL, POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEFAULT,
                        &behavior_mod_sync_driver_api);

#if IS_CENTRAL

// Same timing as layer_sync.c
#define RESEND_FIRST K_SECONDS(3)
#define RESEND_SECOND K_SECONDS(10)

// The mods last sent, so a key event that leaves them as they were sends nothing
static atomic_t sent_mods;

static void send_mods(bool force) {
    uint8_t mods = status_screen_mods();
    atomic_val_t old = atomic_set(&sent_mods, mods);
    if (!force && old == mods) {
        return;
    }

    struct zmk_behavior_binding binding = {
        .behavior_dev = DEVICE_DT_NAME(DT_DRV_INST(0)),
        .param1 = mods,
    };
    struct zmk_behavior_binding_event event = {
        .timestamp = k_uptime_get(),
#if IS_ENABLED(CONFIG_ZMK_SPLIT)
        .source = ZMK_POSITION_STATE_CHANGE_SOURCE_LOCAL,
#endif
    };
    zmk_behavior_invoke_binding(&binding, event, true);
}

static void mods_work_cb(struct k_work *work) { send_mods(false); }

static K_WORK_DEFINE(mods_work, mods_work_cb);

static void resend_work_cb(struct k_work *work) { send_mods(true); }

static K_WORK_DELAYABLE_DEFINE(resend_first_work, resend_work_cb);
static K_WORK_DELAYABLE_DEFINE(resend_second_work, resend_work_cb);

// central.c has updated the held mods by the time the work runs
static int mods_listener_cb(const zmk_event_t *eh) {
    k_work_submit(&mods_work);
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(mod_sync, mods_listener_cb);
ZMK_SUBSCRIPTION(mod_sync, zmk_keycode_state_changed);

// Any connection, to the host or to the left half; resending is harmless
static void connected(struct bt_conn *conn, uint8_t err) {
    if (err) {
        return;
    }
    k_work_reschedule(&resend_first_work, RESEND_FIRST);
    k_work_reschedule(&resend_second_work, RESEND_SECOND);
}

BT_CONN_CB_DEFINE(mod_sync_conn_callbacks) = {
    .connected = connected,
};

#endif // IS_CENTRAL

#endif /* DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT) */
