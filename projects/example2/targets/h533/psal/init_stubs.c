// Copyright (c) 2026 Jan Hofmann (https://github.com/noloops)
// SPDX-License-Identifier: BSL-1.0

/*
 * Empty _init/_fini for __libc_init_array (called from startup_stm32h533xx.s).
 *
 * The firmware is linked with -nostartfiles: startup is handled by ST's Reset_Handler; the newlib
 * startup code (crt0) is not needed. Without crt0, crti/crtn are also absent - they would normally
 * provide these two functions. Static constructors still run via .init_array (see linker script).
 *
 * This is a C file because the names begin with an underscore (reserved identifier); like the ST
 * startup code it is excluded from MISRA analysis.
 */

void _init(void);
void _fini(void);

void _init(void)
{
}

void _fini(void)
{
}
