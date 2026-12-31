// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026, Daniel Palmer

/*- Includes ----------------------------------------------------------------*/
#include "funconfig.h"
#include "ch32fun.h"
#include "vref.h"

/*- Definitions -------------------------------------------------------------*/
#define VREF_PIN            0         // PA0, ADC channel 0
#define VREF_CHANNEL        0
#define ADC_FULL_SCALE      4095
#define ADC_MV              3300      // the ADC's reference is the board's 3.3 V supply
#define ADC_SAMPLES         16        // averaged per reading
#define ADC_CLK_DIV_MASK    0x1ff     // CTLR3's CLK_DIV is a 9 bit code, not a divisor

#ifndef VREF_DIVIDER
#define VREF_DIVIDER        1
#endif
#ifndef VREF_MIN_MV
#define VREF_MIN_MV         3000
#endif
#define VREF_HYSTERESIS_MV  100       // once driving, let go only below VREF_MIN_MV less this

/*- Implementations ---------------------------------------------------------*/

//-----------------------------------------------------------------------------
void vref_init(void)
{
  RCC->APB2PCENR |= RCC_APB2Periph_GPIOA | RCC_APB2Periph_ADC1;
  GPIOA->CFGLR = (GPIOA->CFGLR & ~(0xfu << (VREF_PIN * 4))) |
      (GPIO_CFGLR_IN_ANALOG << (VREF_PIN * 4));

  RCC->APB2PRSTR |= RCC_APB2Periph_ADC1;
  RCC->APB2PRSTR &= ~RCC_APB2Periph_ADC1;
  ADC1->CTLR3 = (ADC1->CTLR3 & ~ADC_CLK_DIV_MASK) | ADC_CLK_Div8; // 6 MHz
  // The longest sample time, 11 ADC clocks: still short, so a divider ahead
  // of PA0 should be 10k or less; a higher one reads low, which is safe
  ADC1->SAMPTR2 = 0x3fffffff;
  ADC1->RSQR1 = 0;            // one conversion per start
  ADC1->RSQR3 = VREF_CHANNEL;
  ADC1->CTLR2 = ADC_ADON | ADC_EXTTRIG | ADC_EXTSEL; // software start
  // No calibration: this chip's ADC has none (CTLR2 bits 7:2 are reserved)
}

//-----------------------------------------------------------------------------
static uint16_t vref_convert(void)
{
  ADC1->CTLR2 |= ADC_SWSTART;
  while (0 == (ADC1->STATR & ADC_EOC));
  return ADC1->RDATAR; // reading it clears EOC
}

//-----------------------------------------------------------------------------
uint16_t vref_mv(void)
{
  uint32_t sum = 0;

  for (int i = 0; i < ADC_SAMPLES; i++)
    sum += vref_convert();

  return (sum * ADC_MV * VREF_DIVIDER) / (ADC_SAMPLES * ADC_FULL_SCALE);
}

//-----------------------------------------------------------------------------
bool vref_ok(uint16_t mv, bool driving)
{
  // Some hysteresis, so a target right at the threshold does not flap
  if (0 == VREF_MIN_MV)
    return true;
  return mv >= (driving ? VREF_MIN_MV - VREF_HYSTERESIS_MV : VREF_MIN_MV);
}
