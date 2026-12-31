// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026, Daniel Palmer

#ifndef _VREF_H_
#define _VREF_H_

#include <stdbool.h>
#include <stdint.h>

// The target's VREF on PA0, through the ADC

void vref_init(void);
// The voltage, in mV, VREF_DIVIDER taken into account
uint16_t vref_mv(void);
// Whether it is high enough to drive the pins at, or, while driving, to
// go on; always true with VREF_MIN_MV 0
bool vref_ok(uint16_t mv, bool driving);

#endif // _VREF_H_
