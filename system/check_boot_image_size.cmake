if(NOT DEFINED BOOT_BIN)
    message(FATAL_ERROR "BOOT_BIN is required")
endif()

if(NOT DEFINED BOOT_FLASH_SIZE)
    message(FATAL_ERROR "BOOT_FLASH_SIZE is required")
endif()

file(SIZE "${BOOT_BIN}" BOOT_BIN_SIZE)
math(EXPR BOOT_FLASH_SIZE_BYTES "${BOOT_FLASH_SIZE}")

if(BOOT_BIN_SIZE GREATER BOOT_FLASH_SIZE_BYTES)
    math(
        EXPR RECOMMENDED_BOOT_FLASH_SIZE
        "((${BOOT_BIN_SIZE} + 4095) / 4096) * 4096"
        OUTPUT_FORMAT HEXADECIMAL
    )
    message(
        FATAL_ERROR
        "Boot image '${BOOT_BIN}' is ${BOOT_BIN_SIZE} bytes, "
        "but CONFIG_BOOT_FLASH_SIZE only reserves ${BOOT_FLASH_SIZE_BYTES} bytes. "
        "Increase CONFIG_BOOT_FLASH_SIZE to at least ${RECOMMENDED_BOOT_FLASH_SIZE}."
    )
endif()
