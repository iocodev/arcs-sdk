#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "assert.h"

#include "boot_mem_chunk.h"
#include "stdio.h"
#include "sysheap.h"

struct boot_mem_chunk_item {
    uint8_t *buf;
    void *caller;
    uint32_t used: 1;
    uint32_t reserved: 31;
};

static struct boot_mem_chunk_item mem_chunk_items[MEM_CHUNK_COUNT];

#define MEM_CHUNK_TRACE 0


int boot_mem_large_chunk_init(void)
{
    portENTER_CRITICAL();
    for (int i = 0; i < MEM_CHUNK_COUNT; i++) {
        mem_chunk_items[i].buf = inram_malloc(32, MEM_CHUNK_SIZE);
        assert(mem_chunk_items[i].buf);
        mem_chunk_items[i].used = 0;
        mem_chunk_items[i].caller = 0;
    }
    portEXIT_CRITICAL();

    return 0;
}

void *boot_mem_large_chunk_get(uint32_t timeout_ms)
{
    uint8_t *ptr = NULL;

    portENTER_CRITICAL();
    for (int i = 0; i < MEM_CHUNK_COUNT; i++) {
        if (!mem_chunk_items[i].used) {
            mem_chunk_items[i].used = 1;
            mem_chunk_items[i].caller = __builtin_return_address(0);
            ptr = mem_chunk_items[i].buf;
            break;
        }
    }

#if MEM_CHUNK_TRACE == 1
    if (ptr == NULL) {
        printf("boot mem large chunk get failed\n");
        for (int i = 0; i < MEM_CHUNK_COUNT; i++) {
            printf("chunk %d: %p, %p, %d\n", i, mem_chunk_items[i].buf, mem_chunk_items[i].caller,
                   mem_chunk_items[i].used);
        }
    } else {
        printf("boot mem large chunk get @ %p, caller: %p\r\n", ptr, __builtin_return_address(0));
    }
#endif

    portEXIT_CRITICAL();

    return ptr;
}

void boot_mem_large_chunk_put(void *ptr)
{
    portENTER_CRITICAL();

#if MEM_CHUNK_TRACE == 1
    printf("boot mem large chunk put @ %p, caller: %p\r\n", ptr, __builtin_return_address(0));
#endif

    for (int i = 0; i < MEM_CHUNK_COUNT; i++) {
        if (ptr == mem_chunk_items[i].buf) {
            // printf("boot mem large chunk put @ %p, caller: %p\r\n", ptr, mem_chunk_items[i].caller);
            mem_chunk_items[i].used = 0;
            mem_chunk_items[i].caller = 0;
            break;
        }
    }

    portEXIT_CRITICAL();
}
