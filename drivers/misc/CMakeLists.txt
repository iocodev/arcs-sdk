# LISA Device Misc
#
# Copyright (c) 2025, LISTENAI
# SPDX-License-Identifier: Apache-2.0

if(CONFIG_LISA_DEVICE)

listenai_library_named(lisa_device_misc)

listenai_library_sources(misc_empty.c)

listenai_library_sources_ifdef(CONFIG_LISA_ADC lisa_adc_dependent.c)

listenai_include_directories(.)

endif() # CONFIG_LISA_DEVICE
