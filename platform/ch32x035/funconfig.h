// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026, Daniel Palmer

#ifndef _FUNCONFIG_H_
#define _FUNCONFIG_H_

// ch32fun's settings. The CH32X035 has no PLL: it runs from its 48 MHz HSI.
#define FUNCONF_USE_DEBUGPRINTF  1     // fsusb.c's debug prints need its _write()
#define FUNCONF_USE_UARTPRINTF   0
#define FUNCONF_SYSTICK_USE_HCLK 1

// HPE needs WCH's "WCH-Interrupt-fast" attribute, which stock GCC lacks
#define FUNCONF_ENABLE_HPE       0

#endif // _FUNCONFIG_H_
