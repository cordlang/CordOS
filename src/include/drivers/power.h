#ifndef CORDOS_POWER_H
#define CORDOS_POWER_H

#include "types.h"

/* Ask the machine to power off (QEMU, VirtualBox, ACPI PM). Does not return
 * if the hypervisor honors the request. */
void machine_power_off(void);

/* Charge 0–100 when a battery is present. VMs report no battery. */
bool power_has_battery(void);
u32 power_battery_percent(void);
bool power_on_ac(void);

/* Ask the machine to enter S3. Returns if the hypervisor ignores it. */
void machine_sleep(void);

#endif
