/*
 * Copyright (c) 2025 Antmicro <www.antmicro.com>
 *
 * SPDX-License-Identifier: Apache-2.0
 */

. += (CONFIG_ROM_START_OFFSET+0x5000);
KEEP(*(.init.*))
