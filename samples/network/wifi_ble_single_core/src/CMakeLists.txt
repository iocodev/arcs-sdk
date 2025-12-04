listenai_library_named(app)
listenai_library_sources(
    main.c
    listen_wifi.c
    arcs_flash_if.c
    listen_ble.c
    app_net_cfg.c
    rom_uart.c
)

listenai_include_directories(
    ./
)
