// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026, Daniel Palmer

#ifndef _DAP_CONFIG_H_
#define _DAP_CONFIG_H_

/*- Includes ----------------------------------------------------------------*/
#include <stdbool.h>
#include <stdint.h>
#include "funconfig.h"
#include "ch32fun.h"

/*
 * WeAct CH32X035 core board. Everything on port A, so the pins are one
 * register write away:
 *
 *   PA0  VREF sense (ADC channel 0), see vref.c
 *   PA1  nRESET, open drain (emulated: this chip's outputs are push-pull only)
 *   PA2  free (UART2 TX, for a serial port later)
 *   PA3  free (UART2 RX)
 *   PA4  SWDIO/TMS
 *   PA5  SWCLK/TCK (SPI1 SCK, should shifting move to SPI1 one day)
 *   PA6  TDO (SPI1 MISO)
 *   PA7  TDI (SPI1 MOSI)
 *   PB12 the board's LED
 *
 * The pins are 3.3 V and not 5 V tolerant: anything else needs a level
 * shifter, with its target side on VREF.
 */
#define DAP_PIN_nRESET                 1
#define DAP_PIN_SWDIO_TMS              4
#define DAP_PIN_SWCLK_TCK              5
#define DAP_PIN_TDO                    6
#define DAP_PIN_TDI                    7

/*- Definitions -------------------------------------------------------------*/
#define DAP_CONFIG_ENABLE_JTAG

#define DAP_CONFIG_DEFAULT_PORT        DAP_PORT_SWD
#define DAP_CONFIG_DEFAULT_CLOCK       1000000 // Hz

#define DAP_CONFIG_PACKET_SIZE         64
#define DAP_CONFIG_PACKET_COUNT        1

#define DAP_CONFIG_JTAG_DEV_COUNT      8

// DAP_CONFIG_PRODUCT_STR must contain "CMSIS-DAP" to be compatible with the standard
#define DAP_CONFIG_VENDOR_STR          "free-dap"
#define DAP_CONFIG_PRODUCT_STR         "CH32X035 CMSIS-DAP"
#define DAP_CONFIG_SER_NUM_STR         app_serial_number
#define DAP_CONFIG_CMSIS_DAP_VER_STR   "2.0.0"

// Vendor command 0x80 reads the target's VREF, see main.c
#define DAP_CONFIG_VENDOR_FN           app_vendor_command

// The bit loops run from RAM: flash wait states would make their timing
// depend on where each one lands. Small enough to spare the RAM.
#define DAP_CONFIG_PERFORMANCE_ATTR    __attribute__((section(".ramfunc"), noinline))

// Pin helpers inlined whatever the optimisation, so the RAM loops call no flash
#define DAP_INLINE                     static inline __attribute__((always_inline))

/*
 * Estimates, not measured yet. Build with -Dclock_test=N and measure SWCLK
 * (PA5): DAP_CONFIG_DELAY_CONSTANT is the N that gives 1 kHz, and
 * DAP_CONFIG_FAST_CLOCK the frequency -Dclock_test=1 gives. The estimate
 * takes the delay loop, run from RAM, at three cycles a turn at 48 MHz.
 */
#define DAP_CONFIG_DELAY_CONSTANT      8000
#define DAP_CONFIG_FAST_CLOCK          2000000 // Hz

/*- Prototypes --------------------------------------------------------------*/
extern char app_serial_number[];
extern bool app_pins_driven;
void app_vendor_command(int index);

/*- Implementations ---------------------------------------------------------*/

//-----------------------------------------------------------------------------
DAP_INLINE void dap_pin_mode(int pin, uint32_t mode)
{
  GPIOA->CFGLR = (GPIOA->CFGLR & ~(0xfu << (pin * 4))) | (mode << (pin * 4));
}

//-----------------------------------------------------------------------------
DAP_INLINE void dap_pin_write(int pin, int value)
{
  if (value)
    GPIOA->BSHR = 1u << pin;
  else
    GPIOA->BCR = 1u << pin;
}

//-----------------------------------------------------------------------------
DAP_INLINE int dap_pin_read(int pin)
{
  return (GPIOA->INDR >> pin) & 1;
}

//-----------------------------------------------------------------------------
DAP_INLINE void DAP_CONFIG_SWCLK_TCK_write(int value)
{
  dap_pin_write(DAP_PIN_SWCLK_TCK, value);
}

//-----------------------------------------------------------------------------
DAP_INLINE void DAP_CONFIG_SWDIO_TMS_write(int value)
{
  dap_pin_write(DAP_PIN_SWDIO_TMS, value);
}

//-----------------------------------------------------------------------------
DAP_INLINE void DAP_CONFIG_TDI_write(int value)
{
  dap_pin_write(DAP_PIN_TDI, value);
}

//-----------------------------------------------------------------------------
DAP_INLINE void DAP_CONFIG_TDO_write(int value)
{
  (void)value; // an input
}

//-----------------------------------------------------------------------------
DAP_INLINE void DAP_CONFIG_nTRST_write(int value)
{
  (void)value; // not wired
}

//-----------------------------------------------------------------------------
DAP_INLINE void DAP_CONFIG_nRESET_write(int value)
{
  // Open drain by hand: driven low, or an input to let go; never driven high
  if (!app_pins_driven)
    return;
  GPIOA->BCR = 1u << DAP_PIN_nRESET;
  dap_pin_mode(DAP_PIN_nRESET, value ? GPIO_CFGLR_IN_FLOAT : GPIO_CFGLR_OUT_50Mhz_PP);
}

//-----------------------------------------------------------------------------
DAP_INLINE int DAP_CONFIG_SWCLK_TCK_read(void)
{
  return dap_pin_read(DAP_PIN_SWCLK_TCK);
}

//-----------------------------------------------------------------------------
DAP_INLINE int DAP_CONFIG_SWDIO_TMS_read(void)
{
  return dap_pin_read(DAP_PIN_SWDIO_TMS);
}

//-----------------------------------------------------------------------------
DAP_INLINE int DAP_CONFIG_TDI_read(void)
{
  return dap_pin_read(DAP_PIN_TDI);
}

//-----------------------------------------------------------------------------
DAP_INLINE int DAP_CONFIG_TDO_read(void)
{
  return dap_pin_read(DAP_PIN_TDO);
}

//-----------------------------------------------------------------------------
DAP_INLINE int DAP_CONFIG_nTRST_read(void)
{
  return 0;
}

//-----------------------------------------------------------------------------
DAP_INLINE int DAP_CONFIG_nRESET_read(void)
{
  return dap_pin_read(DAP_PIN_nRESET);
}

//-----------------------------------------------------------------------------
DAP_INLINE void DAP_CONFIG_SWCLK_TCK_set(void)
{
  GPIOA->BSHR = 1u << DAP_PIN_SWCLK_TCK;
}

//-----------------------------------------------------------------------------
DAP_INLINE void DAP_CONFIG_SWCLK_TCK_clr(void)
{
  GPIOA->BCR = 1u << DAP_PIN_SWCLK_TCK;
}

//-----------------------------------------------------------------------------
DAP_INLINE void DAP_CONFIG_SWDIO_TMS_in(void)
{
  dap_pin_mode(DAP_PIN_SWDIO_TMS, GPIO_CFGLR_IN_FLOAT);
}

//-----------------------------------------------------------------------------
DAP_INLINE void DAP_CONFIG_SWDIO_TMS_out(void)
{
  // Never driven while the pins are let go, for a target without power
  if (app_pins_driven)
    dap_pin_mode(DAP_PIN_SWDIO_TMS, GPIO_CFGLR_OUT_50Mhz_PP);
}

//-----------------------------------------------------------------------------
DAP_INLINE void dap_pins_float(void)
{
  app_pins_driven = false;
  dap_pin_mode(DAP_PIN_SWCLK_TCK, GPIO_CFGLR_IN_FLOAT);
  dap_pin_mode(DAP_PIN_SWDIO_TMS, GPIO_CFGLR_IN_FLOAT);
  dap_pin_mode(DAP_PIN_nRESET, GPIO_CFGLR_IN_FLOAT);
  dap_pin_mode(DAP_PIN_TDI, GPIO_CFGLR_IN_FLOAT);
  dap_pin_mode(DAP_PIN_TDO, GPIO_CFGLR_IN_FLOAT);
}

//-----------------------------------------------------------------------------
DAP_INLINE void dap_pins_connect(bool jtag)
{
  app_pins_driven = true;

  dap_pin_write(DAP_PIN_SWDIO_TMS, 1);
  dap_pin_mode(DAP_PIN_SWDIO_TMS, GPIO_CFGLR_OUT_50Mhz_PP);

  dap_pin_write(DAP_PIN_SWCLK_TCK, 1);
  dap_pin_mode(DAP_PIN_SWCLK_TCK, GPIO_CFGLR_OUT_50Mhz_PP);

  // nRESET let go: an input, its output latch low for when it is pulled
  GPIOA->BCR = 1u << DAP_PIN_nRESET;
  dap_pin_mode(DAP_PIN_nRESET, GPIO_CFGLR_IN_FLOAT);

  dap_pin_mode(DAP_PIN_TDO, GPIO_CFGLR_IN_FLOAT);

  if (jtag)
  {
    dap_pin_write(DAP_PIN_TDI, 1);
    dap_pin_mode(DAP_PIN_TDI, GPIO_CFGLR_OUT_50Mhz_PP);
  }
  else
  {
    dap_pin_mode(DAP_PIN_TDI, GPIO_CFGLR_IN_FLOAT);
  }
}

//-----------------------------------------------------------------------------
DAP_INLINE void DAP_CONFIG_SETUP(void)
{
  RCC->APB2PCENR |= RCC_APB2Periph_GPIOA;
  dap_pins_float();
}

//-----------------------------------------------------------------------------
DAP_INLINE void DAP_CONFIG_DISCONNECT(void)
{
  dap_pins_float();
}

//-----------------------------------------------------------------------------
DAP_INLINE void DAP_CONFIG_CONNECT_SWD(void)
{
  dap_pins_connect(false);
}

//-----------------------------------------------------------------------------
DAP_INLINE void DAP_CONFIG_CONNECT_JTAG(void)
{
  dap_pins_connect(true);
}

//-----------------------------------------------------------------------------
DAP_INLINE void DAP_CONFIG_LED(int index, int state)
{
  (void)index;
  (void)state; // main.c runs the LED from VREF and activity
}

//-----------------------------------------------------------------------------
__attribute__((always_inline))
static inline void DAP_CONFIG_DELAY(uint32_t cycles)
{
  // Full size instructions, the loop word aligned: the same turn time
  // wherever it is inlined
  asm volatile (
    "   .option push \n"
    "   .option norvc \n"
    "   beqz %[cycles], 2f \n"   // none, rather than four billion
    "   .balign 4 \n"
    "1: addi %[cycles], %[cycles], -1 \n"
    "   bnez %[cycles], 1b \n"
    "2: \n"
    "   .option pop \n"
    : [cycles] "+r"(cycles)
  );
}

#endif // _DAP_CONFIG_H_
