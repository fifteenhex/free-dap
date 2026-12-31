// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026, Daniel Palmer

/*
 * Free-DAP on a WeAct CH32X035 core board: CMSIS-DAP v2 over a pair of bulk
 * endpoints, through ch32fun's fsusb. A request arrives in the USB
 * interrupt and is only copied there; it runs here in the main loop while
 * the OUT endpoint NAKs, and the next one is let in once its response is
 * on its way.
 *
 * The target's VREF is watched on PA0. Below VREF_MIN_MV a connect is
 * refused, and pins already driven are let go, so a target without power
 * is never fed through them. Vendor command 0x80 reads it: the answer is
 * 0x80, 0x00 and the millivolts, little endian. In OpenOCD:
 *
 *     cmsis-dap cmd 0x80
 *
 * The LED is off without VREF, on with it, and flickers with requests.
 */

/*- Includes ----------------------------------------------------------------*/
#include <string.h>
#include "funconfig.h"
#include "ch32fun.h"
#include "fsusb.h"
#include "dap.h"
#include "dap_config.h"
#include "vref.h"

/*- Definitions -------------------------------------------------------------*/
#define LED_PIN              PB12
#define VREF_PERIOD_MS       1       // how often VREF is looked at
#define ACTIVITY_MS          50      // the LED's flicker
#define ID_DAP_CONNECT       0x02
#define ID_DAP_TRANSFER      0x05
#define ID_DAP_TRANSFER_BLOCK 0x06
#define ID_DAP_WRITE_ABORT   0x08
#define ID_DAP_SWJ_SEQUENCE  0x12
#define ID_DAP_JTAG_SEQUENCE 0x14
#define ID_DAP_JTAG_IDCODE   0x16
#define ID_DAP_SWD_SEQUENCE  0x1d
#define ID_DAP_VENDOR_0      0x80
#define DAP_TRANSFER_NO_ACK  0x07
#define DAP_PORT_DISABLED    0
#define DAP_OK               0x00
#define DAP_ERROR            0xff
#define VENDOR_VREF          0       // ID_DAP_VENDOR_0 + 0

#ifndef CLOCK_TEST
#define CLOCK_TEST           -1
#endif

/*- Variables ---------------------------------------------------------------*/
struct usb_serial_string usb_serial = { sizeof(usb_serial), USB_DESCR_TYP_STRING, { 0 } };
char app_serial_number[USB_SERIAL_CHARS + 1];
bool app_pins_driven;

static uint8_t app_req[DAP_CONFIG_PACKET_SIZE];
static uint8_t app_resp[DAP_CONFIG_PACKET_SIZE];
static volatile int app_req_size;    // a request waits, written by the USB interrupt
static int app_resp_size;            // its response, waiting for the IN endpoint
static uint16_t app_vref;            // mV, as last read
static bool app_activity;
static uint32_t app_setups_behind;   // fsusb's count of SETUPs behind a pending OUT

/*- Implementations ---------------------------------------------------------*/

//-----------------------------------------------------------------------------
static void serial_number_init(void)
{
  static const char hex[] = "0123456789ABCDEF";
  const uint32_t id[3] = { ESIG->UID0, ESIG->UID1, ESIG->UID2 };

  for (int i = 0; i < USB_SERIAL_CHARS; i++)
  {
    char c = hex[(id[i / 8] >> (28 - 4 * (i % 8))) & 0xf];

    app_serial_number[i] = c;
    usb_serial.wString[i] = c;
  }
  app_serial_number[USB_SERIAL_CHARS] = 0;
}

//-----------------------------------------------------------------------------
static bool time_reached(uint32_t when)
{
  return (int32_t)(funSysTick32() - when) >= 0;
}

//-----------------------------------------------------------------------------
void app_vendor_command(int index)
{
  if (VENDOR_VREF == index)
  {
    app_vref = vref_mv();
    dap_resp_add_byte(DAP_OK);
    dap_resp_add_byte(app_vref & 0xff);
    dap_resp_add_byte(app_vref >> 8);
  }
  else
  {
    dap_resp_add_byte(DAP_ERROR);
  }
}

//-----------------------------------------------------------------------------
static int app_process(int size)
{
  int cmd = app_req[0];

  // A connect is refused without power on the target: the pins stay let go
  if (ID_DAP_CONNECT == cmd)
  {
    app_vref = vref_mv();

    if (!vref_ok(app_vref, false))
    {
      DAP_CONFIG_DISCONNECT();
      app_resp[0] = ID_DAP_CONNECT;
      app_resp[1] = DAP_PORT_DISABLED;
      return 2;
    }
  }

  // With the pins let go, what needs them fails, as a target without power would
  if (!app_pins_driven)
  {
    app_resp[0] = cmd;

    switch (cmd)
    {
      case ID_DAP_TRANSFER:       // no transfers done, no acknowledge
        app_resp[1] = 0;
        app_resp[2] = DAP_TRANSFER_NO_ACK;
        return 3;

      case ID_DAP_TRANSFER_BLOCK:
        app_resp[1] = 0;
        app_resp[2] = 0;
        app_resp[3] = DAP_TRANSFER_NO_ACK;
        return 4;

      case ID_DAP_WRITE_ABORT:
      case ID_DAP_SWJ_SEQUENCE:
      case ID_DAP_JTAG_SEQUENCE:
      case ID_DAP_JTAG_IDCODE:
      case ID_DAP_SWD_SEQUENCE:
        app_resp[1] = DAP_ERROR;
        return 2;
    }
  }

  return dap_process_request(app_req, size, app_resp, sizeof(app_resp));
}

//-----------------------------------------------------------------------------
static void dap_task(void)
{
  // A bus reset empties the endpoints: forget a request or response in flight
  if (!USBFSCTX.USBFS_DevEnumStatus)
  {
    app_req_size = 0;
    app_resp_size = 0;
    return;
  }

  if (app_req_size && !app_resp_size)
  {
    uint32_t resets = USBFSCTX.USBFS_bus_resets;

    app_resp_size = app_process(app_req_size);
    app_activity = true;

    // Reset while it ran: the host has moved on, the answer would be taken
    // for the next request's
    if (resets != USBFSCTX.USBFS_bus_resets || !USBFSCTX.USBFS_DevEnumStatus)
    {
      app_req_size = 0;
      app_resp_size = 0;
      return;
    }
  }

  if (app_resp_size && 0 == USBFS_SendEndpointNEW(USB_DAP_EP_IN, app_resp, app_resp_size, 1))
  {
    app_resp_size = 0;

    // The interrupt writes EP1's control register too, on bus reset and
    // SET_CONFIGURATION
    NVIC_DisableIRQ(USBFS_IRQn);
    app_req_size = 0;
    USBFS_SendACK(USB_DAP_EP_OUT, 0);
    NVIC_EnableIRQ(USBFS_IRQn);
  }
}

//-----------------------------------------------------------------------------
static void vref_task(void)
{
  static uint32_t next;

  if (!time_reached(next))
    return;
  next = funSysTick32() + VREF_PERIOD_MS * DELAY_MS_TIME;

  app_vref = vref_mv();

  // Power gone while connected: let go of the pins until the host connects again
  if (app_pins_driven && !vref_ok(app_vref, true))
    DAP_CONFIG_DISCONNECT();
}

//-----------------------------------------------------------------------------
static void led_task(void)
{
  static uint32_t next;
  static bool lit;

  if (!time_reached(next))
    return;
  next = funSysTick32() + ACTIVITY_MS * DELAY_MS_TIME;

  if (!vref_ok(app_vref, app_pins_driven))
    lit = false;
  else if (app_activity)
    lit = !lit;
  else
    lit = true;
  app_activity = false;

  funDigitalWrite(LED_PIN, lit);
}

//-----------------------------------------------------------------------------
// fsusb's hooks, called from its interrupt

//-----------------------------------------------------------------------------
void HandleDataOut(struct _USBState *ctx, int endp, uint8_t *data, int len)
{
  if (0 == endp)
  {
    ctx->USBFS_SetupReqLen = 0; // no control request here takes data
    return;
  }

  if (USB_DAP_EP_OUT != endp || app_req_size)
    return;

  // A SETUP that came in behind this packet may have left its own length in
  // RX_LEN. CMSIS-DAP requests say how long they are, so take the whole
  // buffer rather than a request cut short.
  if (USBFSCTX.USBFS_setups_behind_out != app_setups_behind)
  {
    app_setups_behind = USBFSCTX.USBFS_setups_behind_out;
    len = DAP_CONFIG_PACKET_SIZE;
  }

  if (len <= 0)
    return;

  memcpy(app_req, data, len);
  app_req_size = len;

  // Hold the next request off until this one is answered
  USBFS_SendNAK(USB_DAP_EP_OUT, 0);
}

//-----------------------------------------------------------------------------
int HandleInRequest(struct _USBState *ctx, int endp, uint8_t *data, int len)
{
  (void)ctx;
  (void)endp;
  (void)data;
  (void)len;
  return 0; // responses go out from dap_task()
}

//-----------------------------------------------------------------------------
int HandleSetupCustom(struct _USBState *ctx, int setup_code)
{
  (void)ctx;
  (void)setup_code;
  return 0; // no class or vendor requests: stall
}

//-----------------------------------------------------------------------------
int main(void)
{
  SystemInit();
  funGpioInitAll();

  funPinMode(LED_PIN, GPIO_CFGLR_OUT_10Mhz_PP);
  funDigitalWrite(LED_PIN, 0);

  dap_init();

  // Calibration: SWCLK runs at the delay given, for a frequency meter
  if (CLOCK_TEST >= 0)
    dap_clock_test(CLOCK_TEST);

  vref_init();
  app_vref = vref_mv();
  serial_number_init();
  USBFSSetup();

  while (1)
  {
    dap_task();
    vref_task();
    led_task();
  }

  return 0;
}
