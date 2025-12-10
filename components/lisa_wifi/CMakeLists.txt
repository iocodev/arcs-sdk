# LISA WiFi
#
# Copyright (c) 2025, LISTENAI
# SPDX-License-Identifier: Apache-2.0

if(CONFIG_LISA_WIFI)

listenai_library_named(lisa_wifi)

listenai_library_sources(
    lisa_wifi.c
)
listenai_include_directories(.)

endif()
