/*
 * Copyright (c) 2026 The ZMK Contributors
 *
 * SPDX-License-Identifier: MIT
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <zmk/ble.h>
#include <zmk/event_manager.h>
#include <zmk/events/split_peripheral_status_changed.h>
#include <zmk/split/role.h>
#include <zmk/split/bluetooth/peripheral.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#if CONFIG_ZMK_SPLIT_ROLE_DYNAMIC_FALLBACK_MS > 0

/* Escape hatch for dongle mode: the half runs no keymap then, so the mode keys only work through
 * the dongle. When the dongle stays away for FALLBACK_MS the half switches itself to standalone,
 * where its own keymap offers every mode key again. The switch is persisted: the half stays
 * standalone until the dongle key is pressed. */

#define FALLBACK_MS CONFIG_ZMK_SPLIT_ROLE_DYNAMIC_FALLBACK_MS
#define FALLBACK_PROFILE CONFIG_ZMK_SPLIT_ROLE_DYNAMIC_FALLBACK_PROFILE

BUILD_ASSERT(FALLBACK_PROFILE < ZMK_BLE_PROFILE_COUNT,
             "ZMK_SPLIT_ROLE_DYNAMIC_FALLBACK_PROFILE is not a valid host profile");

static bool fallback_applies(void) {
    /* Without a learned dongle this is first pairing, which may take longer than the timeout. */
    return !zmk_split_role_is_central() && zmk_split_role_dongle_addr() != NULL &&
           !zmk_split_role_switch_pending();
}

static void fallback_work_cb(struct k_work *work) {
    if (!fallback_applies() || zmk_split_bt_peripheral_is_connected()) {
        return;
    }

    LOG_INF("No dongle for %d ms: switching to standalone on profile %d", FALLBACK_MS,
            FALLBACK_PROFILE);
    int err = zmk_split_role_request_mode(ZMK_SPLIT_MODE_STANDALONE, true, FALLBACK_PROFILE);
    if (err) {
        LOG_WRN("Fallback switch not scheduled (%d)", err);
    }
}

static K_WORK_DELAYABLE_DEFINE(fallback_work, fallback_work_cb);

void zmk_split_mode_fallback_arm(void) {
    if (fallback_applies() && !zmk_split_bt_peripheral_is_connected()) {
        k_work_reschedule(&fallback_work, K_MSEC(FALLBACK_MS));
    }
}

static int mode_fallback_listener(const zmk_event_t *eh) {
    const struct zmk_split_peripheral_status_changed *status =
        as_zmk_split_peripheral_status_changed(eh);

    if (status == NULL) {
        return ZMK_EV_EVENT_BUBBLE;
    }

    if (status->connected) {
        k_work_cancel_delayable(&fallback_work);
    } else {
        /* Link lost, or a connection attempt failed: count from now. */
        zmk_split_mode_fallback_arm();
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(mode_fallback, mode_fallback_listener);
ZMK_SUBSCRIPTION(mode_fallback, zmk_split_peripheral_status_changed);

#endif /* CONFIG_ZMK_SPLIT_ROLE_DYNAMIC_FALLBACK_MS > 0 */
