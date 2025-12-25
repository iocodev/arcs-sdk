# Copyright (c) 2025, LISTENAI
# SPDX-License-Identifier: Apache-2.0

if(CONFIG_APP_PLAYER)

listenai_library_named(app_player)

listenai_library_sources(
    app_player.c
    pa_manager.c
)

listenai_include_directories(.)

add_subdirectory(player)
add_subdirectory(tone)

endif() # CONFIG_APP_PLAYER
