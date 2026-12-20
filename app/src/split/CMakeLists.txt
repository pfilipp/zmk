# Copyright (c) 2022 The ZMK Contributors
# SPDX-License-Identifier: MIT

if (CONFIG_ZMK_SPLIT_BLE)
    add_subdirectory(bluetooth)
endif()

if (CONFIG_ZMK_SPLIT_WIRED)
    add_subdirectory(wired)
endif()

if (CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
    target_sources(app PRIVATE central.c)
    zephyr_linker_sources(SECTIONS ../../include/linker/zmk-split-transport-central.ld)
endif()

if (NOT CONFIG_ZMK_SPLIT_ROLE_CENTRAL OR CONFIG_ZMK_SPLIT_ROLE_DYNAMIC)
    target_sources(app PRIVATE peripheral.c)
    zephyr_linker_sources(SECTIONS ../../include/linker/zmk-split-transport-peripheral.ld)
endif()

target_sources_ifdef(CONFIG_ZMK_SPLIT_ROLE_DYNAMIC app PRIVATE role.c)
target_sources_ifdef(CONFIG_ZMK_SPLIT_ROLE_DYNAMIC app PRIVATE mode_fallback.c)
target_sources_ifdef(CONFIG_ZMK_SPLIT_CENTRAL_MODE_GATE app PRIVATE central_mode_gate.c)