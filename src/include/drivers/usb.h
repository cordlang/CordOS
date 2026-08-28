#ifndef CORDOS_USB_H
#define CORDOS_USB_H

#include "types.h"

#define USB_CLASS_HID    0x03u
#define USB_CLASS_MSC    0x08u
#define USB_CLASS_VIDEO  0x0Eu

struct usb_device {
    u8 addr;
    u16 vendor;
    u16 product;
    u8 ep_in;  /* bulk IN */
    u8 ep_out; /* bulk OUT */
    u8 ep_iso_in;
    u16 maxpkt;
    u16 iso_maxpkt;
    u8 iface_class;
    u8 iface_sub;
    u8 iface_proto;
    u8 vs_iface;
    u8 vs_alt;
    bool high_speed;
    u8 dt_in;
    u8 dt_out;
};

bool usb_ehci_init(void);
bool usb_ehci_present(void);
/* Re-enumerate if the CCS port mask changed. True when the device list changed. */
bool usb_ehci_poll(void);
u32 usb_device_count(void);
const struct usb_device *usb_device_get(u32 index);

int usb_ctrl(u8 addr, u8 reqtype, u8 req, u16 value, u16 index, void *data,
             u16 length);
int usb_bulk(u8 addr, u8 ep, bool in, void *data, u16 length);
/* High-speed isoc IN, one 1 ms frame. Returns bytes, or < 0. */
int usb_isoc_in(u8 addr, u8 ep, u16 maxpkt, void *data, u16 length);

#endif
