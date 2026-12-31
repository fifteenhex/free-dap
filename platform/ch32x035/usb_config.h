// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026, Daniel Palmer

#ifndef _USB_CONFIG_H_
#define _USB_CONFIG_H_

// The layout of the descriptor table follows what ch32fun's fsusb.c (MIT)
// expects, as in its examples_x035/usbdevice.
//
// ch32fun's fsusb.c configuration and the descriptors: one CMSIS-DAP v2
// interface, vendor class with a bulk OUT and a bulk IN endpoint. Hosts
// find it by the "CMSIS-DAP" in its interface string.

#include "funconfig.h"
#include "ch32fun.h"

#define FUSB_BUFFERS_NUMBER    3       // EP0, EP1 and EP2
#define FUSB_EP1_MODE          USBFS_EP_MODE_RX
#define FUSB_EP2_MODE          USBFS_EP_MODE_TX
#define FUSB_SUPPORTS_SLEEP    0
#define FUSB_HID_INTERFACES    0
#define FUSB_HID_USER_REPORTS  0
#define FUSB_USER_HANDLERS     1
#define FUSB_CURSED_TURBO_DMA  0
#define FUSB_IO_PROFILE        0
#define FUSB_USE_HPE           0

#include "usb_defines.h"

// pid.codes test IDs: fine on the bench, not for anything that leaves it
#define USB_VID                0x1209
#define USB_PID                0x0003

#define USB_DAP_EP_OUT         1       // requests
#define USB_DAP_EP_IN          2       // responses
#define USB_DAP_PACKET         64

#define USB_SERIAL_CHARS       24      // the 96 bit chip ID in hex

static const uint8_t device_descriptor[] =
{
  18,                          // bLength
  1,                           // bDescriptorType: device
  0x00, 0x02,                  // bcdUSB 2.00
  0x00, 0x00, 0x00,            // class in the interface
  64,                          // bMaxPacketSize0
  USB_VID & 0xff, USB_VID >> 8,
  USB_PID & 0xff, USB_PID >> 8,
  0x00, 0x01,                  // bcdDevice 1.00
  1,                           // iManufacturer
  2,                           // iProduct
  3,                           // iSerialNumber
  1,                           // bNumConfigurations
};

#define CONFIG_DESC_LEN        (9 + 9 + 7 + 7)

static const uint8_t config_descriptor[] =
{
  // Configuration
  9, 2,
  CONFIG_DESC_LEN & 0xff, CONFIG_DESC_LEN >> 8,
  1,                           // bNumInterfaces
  1,                           // bConfigurationValue
  0,                           // iConfiguration
  0x80,                        // bus powered
  50,                          // 100 mA

  // Interface 0: CMSIS-DAP v2
  9, 4,
  0,                           // bInterfaceNumber
  0,                           // bAlternateSetting
  2,                           // bNumEndpoints
  0xff, 0x00, 0x00,            // vendor class
  4,                           // iInterface: "... CMSIS-DAP"

  // Bulk OUT first, then bulk IN, as CMSIS-DAP v2 has them
  7, 5,
  USB_DAP_EP_OUT,
  0x02,                        // bulk
  USB_DAP_PACKET, 0x00,
  0,

  7, 5,
  0x80 | USB_DAP_EP_IN,
  0x02,
  USB_DAP_PACKET, 0x00,
  0,
};
_Static_assert(sizeof(config_descriptor) == CONFIG_DESC_LEN, "wTotalLength");

#define STR_MANUFACTURER       u"free-dap"
#define STR_PRODUCT            u"CH32X035 CMSIS-DAP"
#define STR_INTERFACE          u"CH32X035 CMSIS-DAP"

struct usb_string_descriptor_struct
{
  uint8_t bLength;
  uint8_t bDescriptorType;
  uint16_t wString[];
};

static const struct usb_string_descriptor_struct string0 = { 4, USB_DESCR_TYP_STRING, { 0x0409 } };
static const struct usb_string_descriptor_struct string1 =
    { sizeof(STR_MANUFACTURER), USB_DESCR_TYP_STRING, STR_MANUFACTURER };
static const struct usb_string_descriptor_struct string2 =
    { sizeof(STR_PRODUCT), USB_DESCR_TYP_STRING, STR_PRODUCT };
static const struct usb_string_descriptor_struct string4 =
    { sizeof(STR_INTERFACE), USB_DESCR_TYP_STRING, STR_INTERFACE };

// The chip's unique ID, filled in by main.c
struct usb_serial_string
{
  uint8_t bLength;
  uint8_t bDescriptorType;
  uint16_t wString[USB_SERIAL_CHARS];
};
extern struct usb_serial_string usb_serial;

// What fsusb hands out for each GET_DESCRIPTOR wValue/wIndex pair
static const struct descriptor_list_struct
{
  uint32_t lIndexValue;
  const uint8_t *addr;
  uint8_t length;
} descriptor_list[] =
{
  { 0x00000100, device_descriptor, sizeof(device_descriptor) },
  { 0x00000200, config_descriptor, sizeof(config_descriptor) },
  { 0x00000300, (const uint8_t *)&string0, 4 },
  { 0x04090301, (const uint8_t *)&string1, sizeof(STR_MANUFACTURER) },
  { 0x04090302, (const uint8_t *)&string2, sizeof(STR_PRODUCT) },
  { 0x04090303, (const uint8_t *)&usb_serial, sizeof(usb_serial) },
  { 0x04090304, (const uint8_t *)&string4, sizeof(STR_INTERFACE) },
};

#define DESCRIPTOR_LIST_ENTRIES (sizeof(descriptor_list) / sizeof(descriptor_list[0]))

#endif // _USB_CONFIG_H_
