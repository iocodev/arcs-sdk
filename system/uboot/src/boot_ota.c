/*
 * Boot OTA升级模块
 * 
 * 支持TXZ压缩格式的固件升级
 * 移植自 lsboot/src/mods/partab/ptota.c 并适配新芯片
 */

#include "boot_ota.h"
#include "boot_nvs.h"
#include "boot_partab.h"
#include "boot_crc32.h"
#include "syslog.h"
#include "xzdec/include/xz.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

/*
 * 八进制字符串转整数 (用于解析TAR头)
 */
static int oct_to_int(const char *p, int width)
{
    int val = 0;
    while (width--) {
        char c = *p++;
        if (c == 0) {
            return val;
        }
        if (c >= '0' && c <= '7') {
            val = val * 8 + (c - '0');
        } else if (c == ' ') {
            /* 忽略空格 */
        } else {
            return -1;
        }
    }
    return val;
}

/*
 * 路径匹配 (简单通配符匹配)
 */
static bool path_match(const char *path, const char *pattern)
{
    if (pattern == NULL || path == NULL) {
        return false;
    }

    /* 若 pattern 不含路径分隔符，则仅按文件名匹配；否则按完整路径匹配 */
    const char *path_use = path;
    if (!strchr(pattern, '/') && !strchr(pattern, '\\')) {
        const char *last_slash = strrchr(path, '/');
        const char *last_bslash = strrchr(path, '\\');
        const char *base = path;
        if (last_slash && last_bslash) {
            base = (last_slash > last_bslash) ? last_slash + 1 : last_bslash + 1;
        } else if (last_slash) {
            base = last_slash + 1;
        } else if (last_bslash) {
            base = last_bslash + 1;
        }
        path_use = base;
    }

    /* 归一化：转小写并去掉可选的 .bin 后缀，便于无视大小写及后缀比较 */
    char norm_path[128] = {0};
    char norm_pattern[128] = {0};

    size_t i = 0;
    for (; path_use[i] && i < sizeof(norm_path) - 1; i++) {
        norm_path[i] = (char)tolower((unsigned char)path_use[i]);
    }
    norm_path[i] = '\0';

    for (i = 0; pattern[i] && i < sizeof(norm_pattern) - 1; i++) {
        norm_pattern[i] = (char)tolower((unsigned char)pattern[i]);
    }
    norm_pattern[i] = '\0';

    /* 去掉末尾的 .bin */
    size_t lp = strlen(norm_path);
    if (lp > 4 && strcmp(&norm_path[lp - 4], ".bin") == 0) {
        norm_path[lp - 4] = '\0';
    }
    size_t lpat = strlen(norm_pattern);
    if (lpat > 4 && strcmp(&norm_pattern[lpat - 4], ".bin") == 0) {
        norm_pattern[lpat - 4] = '\0';
    }

    path = norm_path;
    pattern = norm_pattern;

    while (*pattern) {
        if (*pattern == '*') {
            /* 通配符: 匹配任意字符直到下一个pattern字符 */
            pattern++;
            while (*path && *path != *pattern) {
                path++;
            }
            if (!*path && *pattern) {
                return false;
            }
        } else if (*pattern == '/' || *pattern == '\\') {
            /* 路径分隔符: 匹配 / 或 \ */
            if (*path != '/' && *path != '\\') {
                return false;
            }
            pattern++;
            path++;
        } else {
            /* 普通字符: 精确匹配 */
            if (*path != *pattern) {
                return false;
            }
            pattern++;
            path++;
        }
    }

    return (*path == 0);
}

/*
 * TAR解析状态
 */
typedef struct {
    ota_param_t *param;
    ota_file_t  *current_file;
    bool        is_header;
    int         remaining_size;
    int         write_pos;
} tar_state_t;

static tar_state_t g_tar_state;

/*
 * 处理TAR数据块
 */
static int process_tar_data(uint32_t data_addr, uint32_t data_size)
{
    tar_state_t *state = &g_tar_state;
    
    for (tar_blk_t *tar = (tar_blk_t *)data_addr; 
         (uint32_t)tar < data_addr + data_size; 
         tar++) {
        
        if (state->is_header) {
            /* 处理TAR头 */
            switch (tar->hdr.typeflag) {
            case TAR_TYPE_DIRTYPE:
                printk("ota: dir(%s)\n", tar->hdr.name);
                continue;
            case TAR_TYPE_REGTYPE:
            case TAR_TYPE_AREGTYPE:
                break;
            default:
                printk("ota: unknown type(%d)\n", tar->hdr.typeflag);
                return -1;
            }
            
            /* 解析文件大小 */
            state->remaining_size = oct_to_int(tar->hdr.size, 12);
            if (state->remaining_size <= 0) {
                continue;
            }
            
            /* 查找匹配的文件映射 */
            state->current_file = NULL;
            for (ota_file_t *f = state->param->files; f->path_match; f++) {
                if (path_match(tar->hdr.name, f->path_match)) {
                    if (state->remaining_size <= (int)f->part_size) {
                        state->current_file = f;
                        f->file_size = state->remaining_size;
                    } else {
                        printk("ota: file too large (%d > %d)\n", 
                               state->remaining_size, f->part_size);
                    }
                    break;
                }
            }
            
            state->is_header = false;
            state->write_pos = 0;
            
            if (state->current_file) {
                printk("ota: match %s -> 0x%08x (%d bytes)\n", 
                       tar->hdr.name, state->current_file->part_base, 
                       state->remaining_size);
                /* 擦除目标分区 */
                boot_nvs_erase(state->current_file->part_base, 
                               state->remaining_size);
            } else {
                printk("ota: skip %s (%d bytes)\n", tar->hdr.name, 
                       state->remaining_size);
            }
        } else {
            /* 处理文件数据 */
            int left = data_addr + data_size - (uint32_t)tar;
            int to_write = (left < state->remaining_size) ? left : state->remaining_size;
            
            if (state->current_file && state->current_file->file_size > 0) {
                /* 写入数据 */
                boot_nvs_write(state->current_file->part_base + state->write_pos,
                              tar, to_write);
                state->write_pos += to_write;
            }
            
            state->remaining_size -= to_write;
            
            if (state->remaining_size <= 0) {
                /* 文件处理完成 */
                state->is_header = true;
                /* 跳过填充到块边界的数据 */
                int skip = (to_write + TAR_BLOCK_SIZE - 1) / TAR_BLOCK_SIZE - 1;
                tar += skip;
            } else {
                /* 还有更多数据，跳出等待下一批 */
                break;
            }
        }
    }
    
    return 0;
}

/*
 * TXZ解压升级
 */
int boot_ota_txz_update(boot_config_t *cfg, partition_t *ota_part)
{
    int ret = 0;
    struct xz_dec *dec = NULL;
    uint8_t *ibuf = NULL;
    uint8_t *obuf = NULL;
    ota_param_t param;
    
    printk("ota: txz update start\n");
    printk("ota: src=0x%08x size=0x%x\n", ota_part->base, ota_part->size);
    
    /* 设置文件映射 */
    memset(&param, 0, sizeof(param));
    param.src_addr = ota_part->base;
    param.src_size = ota_part->size;
    
    ret = boot_ota_set_file_map(&param, cfg);
    if (ret != 0) {
        printk("ota: set file map failed\n");
        return -1;
    }
    
    /* 初始化TAR状态 */
    memset(&g_tar_state, 0, sizeof(g_tar_state));
    g_tar_state.param = &param;
    g_tar_state.is_header = true;
    
    /* 初始化XZ解压器 */
    dec = xz_dec_init(XZ_PREALLOC, TXZ_DICT_MAX);
    if (dec == NULL) {
        printk("ota: xz_dec_init failed\n");
        return -1;
    }
    
    /* 分配缓冲区 */
    ibuf = malloc(TXZ_INPUT_BUF_SIZE);
    obuf = malloc(TXZ_OUTPUT_BUF_SIZE);
    if (ibuf == NULL || obuf == NULL) {
        printk("ota: malloc failed\n");
        ret = -1;
        goto cleanup;
    }
    
    /* 解压循环 */
    struct xz_buf buf = {
        .in = ibuf,
        .in_pos = 0,
        .in_size = 0,
        .out = obuf,
        .out_pos = 0,
        .out_size = TXZ_OUTPUT_BUF_SIZE,
    };
    
    uint32_t src_pos = 0;
    
    while (1) {
        /* 读取更多输入数据 */
        if (buf.in_pos == buf.in_size) {
            uint32_t left = param.src_size - src_pos;
            if (left > 0) {
                buf.in_pos = 0;
                buf.in_size = (left < TXZ_INPUT_BUF_SIZE) ? left : TXZ_INPUT_BUF_SIZE;
                boot_nvs_read((void *)buf.in, (void *)(param.src_addr + src_pos), buf.in_size);
                src_pos += buf.in_size;
            }
        }
        
        /* 运行解压器 */
        enum xz_ret xret = xz_dec_run(dec, &buf);
        
        if (xret != XZ_OK && xret != XZ_STREAM_END) {
            printk("ota: xz_dec_run error %d\n", xret);
            ret = -1;
            break;
        }
        
        /* 处理输出数据 */
        if (buf.out_pos == buf.out_size) {
            ret = process_tar_data((uint32_t)buf.out, buf.out_pos);
            if (ret != 0) {
                break;
            }
            buf.out_pos = 0;
            buf.out = obuf;
            buf.out_size = TXZ_OUTPUT_BUF_SIZE;
        }
        
        /* 解压完成 */
        if (xret == XZ_STREAM_END) {
            if (buf.out_pos > 0) {
                ret = process_tar_data((uint32_t)buf.out, buf.out_pos);
            }
            break;
        }
    }
    
    if (ret == 0) {
        printk("ota: txz update success\n");
    }
    
cleanup:
    if (dec) {
        xz_dec_end(dec);
    }
    if (ibuf) {
        free(ibuf);
    }
    if (obuf) {
        free(obuf);
    }
    
    return ret;
}

/*
 * 设置文件映射
 * 默认映射: *.bin -> APP分区
 */
int boot_ota_set_file_map(ota_param_t *param, boot_config_t *cfg)
{
    partition_t *app_part;
    int idx = 0;

	for (int i = 0; i < cfg->part_count; i++) {
		if (cfg->partitions[i].flags & PART_FLAG_VALID && strcmp(cfg->partitions[i].name, "OTA_TXZ") != 0) {
			param->files[idx].path_match = cfg->partitions[i].name;
			param->files[idx].part_base = cfg->partitions[i].base;
			param->files[idx].part_size = cfg->partitions[i].size;
			param->files[idx].file_size = 0;
			idx++;
		}
	}
	param->files[idx].path_match = NULL;
    
    return idx > 0 ? 0 : -1;
}

