listenai_library_named(app)
listenai_library_sources(
    main.c
    listen_ble.c
    app_net_cfg.c
    rom_uart.c
    fs/user_fs.c
)

listenai_include_directories(
    ./
    fs/
)
