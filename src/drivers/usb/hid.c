#include "usb_hid.h"
#include "usb.h"
#include "serial.h"

void usb_hid_init(void)
{
    u32 n;
    u32 i;
    u32 hid_n = 0;

    if (!usb_ehci_present()) {
        serial_write("usb_hid: no xHCI; EHCI HID TBD\n");
        return;
    }

    n = usb_device_count();
    for (i = 0; i < n; ++i) {
        const struct usb_device *dev = usb_device_get(i);

        if (dev == NULL) {
            continue;
        }
        if (dev->iface_class == USB_CLASS_HID) {
            ++hid_n;
            serial_write("usb_hid: class-3 device addr=");
            serial_print_u32(dev->addr);
            serial_write(" vid=");
            serial_print_hex(dev->vendor);
            serial_write(" pid=");
            serial_print_hex(dev->product);
            serial_write(" (driver TBD)\n");
        }
    }

    if (hid_n == 0u) {
        serial_write("usb_hid: no xHCI; EHCI HID TBD\n");
    } else {
        serial_write("usb_hid: found ");
        serial_print_u32(hid_n);
        serial_write(" HID iface(s); interrupt pipe TBD\n");
    }
}
