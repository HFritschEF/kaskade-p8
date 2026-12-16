/* SPDX-License-Identifier: GPL-3.0-only */
/* Kaskade Raw: was kaskade.c aus dem FM1-Open-SDK braucht, hier ohne SDK. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#define FM1_BLOCK_FRAMES 128
#define FM1_AUDIO_CODE              /* läuft aus dem Flash (XIP mit Cache), wie MC-1 */
#define FM1_FLASH_SECTOR_BYTES 4096U
enum fm1_flash_result { FM1_FLASH_OK = 0, FM1_FLASH_INVALID = -1, FM1_FLASH_IO = -2, FM1_FLASH_BUSY = -3,
    FM1_FLASH_NEEDS_ERASE = -4, FM1_FLASH_CONTEXT = -5, FM1_FLASH_UNAVAILABLE = -6 };
uint32_t fm1_flash_size(void);
int fm1_flash_read(uint32_t offset, void *data, size_t bytes);
int fm1_flash_write(uint32_t offset, const void *data, size_t bytes);
int fm1_flash_erase(uint32_t offset);
