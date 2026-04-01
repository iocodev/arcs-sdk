#ifndef __BOOT_MEM_CHUNK__
#define __BOOT_MEM_CHUNK__

#define MEM_CHUNK_COUNT 6

/* 预留多点空间 */
#define MEM_CHUNK_SIZE  (64 * 1024 + 24 + 24)

int boot_mem_large_chunk_init(void);
void *boot_mem_large_chunk_get(uint32_t timeout_ms);
void boot_mem_large_chunk_put(void *ptr);

#endif
