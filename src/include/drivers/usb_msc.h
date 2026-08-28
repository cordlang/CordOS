#ifndef CORDOS_USB_MSC_H
#define CORDOS_USB_MSC_H

#include "types.h"

void usb_msc_init(void);
/* Re-scan EHCI ports and (re)mount a mass-storage device.
 * True when the device list or the FAT file list changed. */
bool usb_msc_poll(void);
bool usb_msc_present(void);
int usb_msc_lookup(const char *name, u32 *out_size);
int usb_msc_read(const char *name, u32 off, void *buf, u32 len);
int usb_msc_list(void (*cb)(const char *name, u32 size, void *arg), void *arg);

#endif
