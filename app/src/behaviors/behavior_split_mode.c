/*
 * Copyright (c) 2026 The ZMK Contributors
 *
 * SPDX-License-Identifier: MIT
 */

#define DT_DRV_COMPAT zmk_behavior_split_mode

#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <drivers/behavior.h>
#include <dt-bindings/zmk/split_mode.h>
#include <zmk/behavior.h>
#include <zmk/split/role.h>
#include <zmk/events/position_state_changed.h>
#if IS_ENABLED(CONFIG_ZMK_SPLIT_BLE)
#include <zmk/split/bluetooth/service.h>
#endif

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_DYNAMIC)
#include <zmk/ble.h>
#endif

#if IS_ENABLED(CONFIG_ZMK_SPLIT_CENTRAL_MODE_GATE)
#include <zmk/split/central_mode_gate.h>
#endif

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_DYNAMIC)

static int handle_pressed(struct zmk_behavior_binding *binding,
                          struct zmk_behavior_binding_event event) {
    bool host_cmd = binding->param1 == SPLIT_MODE_HOST_CMD;
    enum zmk_split_mode requested = host_cmd ? ZMK_SPLIT_MODE_STANDALONE : ZMK_SPLIT_MODE_DONGLE;

    if (host_cmd && binding->param2 >= ZMK_BLE_PROFILE_COUNT) {
        LOG_ERR("Host profile %d out of range (max %d)", binding->param2,
                ZMK_BLE_PROFILE_COUNT - 1);
        return ZMK_BEHAVIOR_OPAQUE;
    }

    if (requested == zmk_split_role_get_mode()) {
        if (host_cmd) {
            /* Already standalone: just change the host profile, no reboot. This runs on the
             * system work queue (local keymap), never in a BLE callback. */
            int err = zmk_ble_prof_select_persist(binding->param2);
            if (err) {
                LOG_ERR("Failed to select host profile %d (%d)", binding->param2, err);
            }
        } else {
            LOG_DBG("Already in dongle mode");
        }
        return ZMK_BEHAVIOR_OPAQUE;
    }

    int err = zmk_split_role_request_mode(requested, host_cmd, binding->param2);
    if (err == -EBUSY) {
        LOG_DBG("Mode switch already in progress");
    } else if (err) {
        LOG_ERR("Failed to request split mode %d (%d)", requested, err);
    }
    return ZMK_BEHAVIOR_OPAQUE;
}

#elif IS_ENABLED(CONFIG_ZMK_SPLIT_CENTRAL_MODE_GATE)

static int handle_pressed(struct zmk_behavior_binding *binding,
                          struct zmk_behavior_binding_event event) {
    if (binding->param1 != SPLIT_MODE_HOST_CMD) {
        /* Back to dongle mode is signalled by the standalone half reconnecting to us. */
        return ZMK_BEHAVIOR_OPAQUE;
    }

    if (event.source == ZMK_POSITION_STATE_CHANGE_SOURCE_LOCAL) {
        LOG_WRN("split_mode pressed on the dongle itself; ignoring");
        return ZMK_BEHAVIOR_OPAQUE;
    }

    int err = zmk_split_central_mode_gate_enter_standalone(event.source);
    if (err) {
        LOG_ERR("Failed to enter standalone mode (%d)", err);
    }
    return ZMK_BEHAVIOR_OPAQUE;
}

#else

static int handle_pressed(struct zmk_behavior_binding *binding,
                          struct zmk_behavior_binding_event event) {
    /* Plain peripheral (the right half): the centrals handle the switch. */
    return ZMK_BEHAVIOR_OPAQUE;
}

#endif

static int on_keymap_binding_pressed(struct zmk_behavior_binding *binding,
                                     struct zmk_behavior_binding_event event) {
    return handle_pressed(binding, event);
}

static int on_keymap_binding_released(struct zmk_behavior_binding *binding,
                                      struct zmk_behavior_binding_event event) {
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api behavior_split_mode_driver_api = {
    .binding_pressed = on_keymap_binding_pressed,
    .binding_released = on_keymap_binding_released,
    .locality = BEHAVIOR_LOCALITY_GLOBAL,
#if IS_ENABLED(CONFIG_ZMK_BEHAVIOR_METADATA)
    .get_parameter_metadata = zmk_behavior_get_empty_param_metadata,
#endif
};

#if IS_ENABLED(CONFIG_ZMK_SPLIT_BLE)
/* The BLE split link forwards behaviors by device name in a fixed 9-byte field; a longer node
 * name is silently truncated on the wire and the peripheral then finds no such behavior. */
BUILD_ASSERT(sizeof(DEVICE_DT_NAME(DT_DRV_INST(0))) <= ZMK_SPLIT_RUN_BEHAVIOR_DEV_LEN,
             "split_mode node name must be at most 8 characters");
#endif

BEHAVIOR_DT_INST_DEFINE(0, NULL, NULL, NULL, NULL, POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEFAULT,
                        &behavior_split_mode_driver_api);

#endif /* DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT) */
