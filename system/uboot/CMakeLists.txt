cmake_minimum_required(VERSION 3.19)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(_BOOT_ARCS_BASE "${ARCS_SDK_BASE}")
if(NOT _BOOT_ARCS_BASE)
    set(_BOOT_ARCS_BASE "$ENV{ARCS_BASE}")
endif()

if(NOT _BOOT_ARCS_BASE)
    message(FATAL_ERROR "ARCS_SDK_BASE or ARCS_BASE must be set")
endif()

set(LISTENAI_MODULES_DIR_LIST
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

find_package(listenai-cmake REQUIRED HINTS ${CMAKE_CURRENT_SOURCE_DIR} ${_BOOT_ARCS_BASE})

if(NOT DEFINED CONFIG_DEFAULT)
    set(CONFIG_DEFAULT "${CMAKE_CURRENT_SOURCE_DIR}/prj.conf")
endif()

project(boot C CXX ASM)

if(NOT DEFINED BOARD)
    set(BOARD arcs_evb CACHE STRING "Target board")
endif()

message(STATUS "boot target board: ${BOARD}")

set(BOOT_STANDALONE_BUILD ON)

set(CONFIG_ARCS_AP_CORE ON)
set(CONFIG_HARTID 0)

listenai_add_executable(${PROJECT_NAME})
target_link_options(${PROJECT_NAME} PRIVATE -Wl,--gc-sections)

listenai_add_linker_section(
    FILE ${CMAKE_CURRENT_SOURCE_DIR}/linker/boot-components.ld
    SLOT COMPONENTS
    SORT_KEY "05-boot"
)

listenai_compile_definitions(
    CONFIG_ARCS_AP_CORE=1
    CONFIG_HARTID=0
    CONFIG_MEM_SRAM_BASE=0x20050000
    CONFIG_MEM_SRAM_SIZE=0x60000
    CONFIG_MEM_FLASH_BASE=0x30000000
    CONFIG_MEM_FLASH_SIZE=0x3F000
    CONFIG_MEM_ILM_BASE=0x00080000
    CONFIG_MEM_ILM_SIZE=0x4000
    CONFIG_MEM_DLM_BASE=0x00100000
    CONFIG_MEM_DLM_SIZE=0x2000
    CONFIG_MEM_INTERRUPT_STACK_SIZE=0x2000
    CONFIG_MEM_HEAP_SIZE=512
)

listenai_set_linker_script(${_BOOT_ARCS_BASE}/soc/common/system.ld)
