/*
 * Copyright 2005-2026 Haiku, Inc.
 * Distributed under the terms of the MIT License.
 *
 * PS/2 hid device driver
 *
 * Authors (in chronological order):
 *		Marcus Overhagen (marcus@overhagen.de)
 *		Lee de Byl (lee@32kb.net)
 */


#include <string.h>

#include <ACPI.h>
#include <arch/int.h>
#include <device_manager.h>
#include <KernelExport.h>

extern "C" {
#include "acpi.h"
}

#include "PS2.h"
#include "ps2_defs.h"


#define PS2_HID_DRIVER_MODULE_NAME "drivers/input/ps2_hid/driver_v1"


struct device_resources {
	uint16	ports[2];
	uint32	port_count;
	uint32	irq;
		// 0 if the device declares none
	uint8	triggering;
	uint8	polarity;
};


static const char* const kKeyboardIDs[] = {"PNP0303", "PNP030B", NULL};
static const char* const kMouseIDs[] = {"PNP0F03", "PNP0F13", NULL};

static device_manager_info* sDeviceManager;
static ps2_module_info* sPS2;
static int32 sAttachedCount;


static bool
matches(const char* id, const char* const* ids)
{
	for (; *ids != NULL; ids++) {
		if (strcmp(id, *ids) == 0)
			return true;
	}

	return false;
}


/*!	Checks if the hardware or one of the compatible IDs of the ACPI device
	\a node is among the \a ids.
*/
static bool
is_device(device_node* node, const char* const* ids)
{
	device_attr* attr = NULL;
	while (sDeviceManager->get_next_attr(node, &attr) == B_OK) {
		if ((strcmp(attr->name, ACPI_DEVICE_HID_ITEM) == 0
				|| strcmp(attr->name, ACPI_DEVICE_CID_ITEM) == 0)
			&& matches(attr->value.string, ids)) {
			return true;
		}
	}

	return false;
}


/*!	Finds the first present ACPI device with one of the \a ids. */
static status_t
find_device(acpi_module_info* acpi, const char* const* ids, char* path, size_t length)
{
	for (; *ids != NULL; ids++) {
		if (acpi->get_device(*ids, 0, path, length) == B_OK)
			return B_OK;
	}

	return B_ENTRY_NOT_FOUND;
}


static bool
has_acpi_device()
{
	acpi_module_info* acpi;
	if (get_module(B_ACPI_MODULE_NAME, (module_info**)&acpi) != B_OK)
		return false;

	char path[256];
	bool found = find_device(acpi, kKeyboardIDs, path, sizeof(path)) == B_OK
		|| find_device(acpi, kMouseIDs, path, sizeof(path)) == B_OK;

	put_module(B_ACPI_MODULE_NAME);
	return found;
}


//	#pragma mark - resources


static void
read_port(uint16 port, device_resources* device)
{
	if (device->port_count < B_COUNT_OF(device->ports))
		device->ports[device->port_count] = port;

	device->port_count++;
}


template<typename Resource>
static void
read_interrupt(const Resource& resource, device_resources* device)
{
	if (device->irq != 0 || resource.InterruptCount == 0)
		return;

	device->irq = resource.Interrupts[0];
	device->triggering = resource.Triggering;
	device->polarity = resource.Polarity;
}


static acpi_status
resource_callback(ACPI_RESOURCE* resource, void* context)
{
	device_resources* device = (device_resources*)context;

	switch (resource->Type) {
		case ACPI_RESOURCE_TYPE_IO:
			read_port(resource->Data.Io.Minimum, device);
			break;
		case ACPI_RESOURCE_TYPE_FIXED_IO:
			read_port(resource->Data.FixedIo.Address, device);
			break;
		case ACPI_RESOURCE_TYPE_IRQ:
			read_interrupt(resource->Data.Irq, device);
			break;
		case ACPI_RESOURCE_TYPE_EXTENDED_IRQ:
			read_interrupt(resource->Data.ExtendedIrq, device);
			break;
	}

	return AE_OK;
}


/*!	Reads the current resources of the ACPI device with one of the \a ids. */
static device_resources
read_resources(acpi_module_info* acpi, const char* const* ids)
{
	device_resources device = {};

	char path[256];
	acpi_handle handle;
	if (find_device(acpi, ids, path, sizeof(path)) == B_OK
		&& acpi->get_handle(NULL, path, &handle) == B_OK) {
		acpi->walk_resources(handle, (ACPI_STRING)"_CRS", resource_callback, &device);
	}

	return device;
}


/*!	Uses the interrupt the \a device declares, if any, and configures it
	accordingly. Otherwise \a _irq and its configuration are left untouched.
*/
static void
setup_interrupt(const device_resources& device, int32* _irq)
{
	if (device.irq == 0)
		return;

	*_irq = device.irq;

	// TODO: Should an interrupt source override in the MADT take precedence?
	// The kernel doesn't tell which interrupts it has configured that way.

	bool edge = device.triggering == ACPI_EDGE_SENSITIVE;
	bool activeLow = device.polarity == ACPI_ACTIVE_LOW;

	dprintf("ps2_hid: irq %" B_PRId32 " is %s triggered, active %s\n", *_irq,
		edge ? "edge" : "level", activeLow ? "low" : "high");

	arch_int_configure_io_interrupt(*_irq, edge ? B_EDGE_TRIGGERED : B_LEVEL_TRIGGERED,
		activeLow ? B_LOW_ACTIVE_POLARITY : B_HIGH_ACTIVE_POLARITY);
}


/*!	Replaces the legacy defaults in \a resources with what the firmware
	declares for the keyboard and mouse, as far as it can be trusted.
*/
static void
read_acpi_resources(ps2_resources* resources)
{
	acpi_module_info* acpi;
	if (get_module(B_ACPI_MODULE_NAME, (module_info**)&acpi) != B_OK)
		return;

	device_resources keyboard = read_resources(acpi, kKeyboardIDs);
	device_resources mouse = read_resources(acpi, kMouseIDs);

	// The ports usually belong to the keyboard, but some firmware declares
	// them with the mouse instead. Anything but a data port followed by its
	// control port is bogus.
	const device_resources& controller = keyboard.port_count != 0 ? keyboard : mouse;
	if (controller.port_count == 2
		&& controller.ports[1] - controller.ports[0] == PS2_PORT_CTRL - PS2_PORT_DATA) {
		resources->data_port = controller.ports[0];
		resources->ctrl_port = controller.ports[1];
	} else if (controller.port_count != 0) {
		dprintf("ps2_hid: ignoring invalid ports declared by ACPI\n");
	}

	setup_interrupt(keyboard, &resources->keyboard_irq);
	setup_interrupt(mouse, &resources->mouse_irq);

	put_module(B_ACPI_MODULE_NAME);
}


//	#pragma mark - driver module API


static float
supports_device(device_node* parent)
{
	const char* bus;
	if (sDeviceManager->get_attr_string(parent, B_DEVICE_BUS, &bus, false) != B_OK)
		return -1;

	if (strcmp(bus, "acpi") == 0)
		return (is_device(parent, kKeyboardIDs) || is_device(parent, kMouseIDs)) ? 0.6 : 0.0;

	// The legacy location is only worth probing if the firmware doesn't
	// describe any of the controller's devices.
	if (strcmp(bus, "isa") == 0)
		return has_acpi_device() ? 0.0 : 0.6;

	return 0.0;
}


static status_t
register_device(device_node* parent)
{
	const char* name = "PS/2 Controller";
	if (is_device(parent, kKeyboardIDs))
		name = "PS/2 Keyboard";
	else if (is_device(parent, kMouseIDs))
		name = "PS/2 Mouse";

	device_attr attrs[] = {
		{B_DEVICE_PRETTY_NAME, B_STRING_TYPE, {.string = name}},
		{B_DEVICE_FLAGS, B_UINT32_TYPE, {.ui32 = B_KEEP_DRIVER_LOADED}},
		{}
	};

	return sDeviceManager->register_node(parent, PS2_HID_DRIVER_MODULE_NAME, attrs, NULL, NULL);
}


static status_t
init_driver(device_node* node, void** _cookie)
{
	if (sAttachedCount > 0) {
		sAttachedCount++;
		return B_OK;
	}

	ps2_resources resources = {PS2_PORT_DATA, PS2_PORT_CTRL, INT_PS2_KEYBOARD, INT_PS2_MOUSE};
	read_acpi_resources(&resources);

	status_t status = sPS2->init(&resources);
	if (status == B_OK)
		sAttachedCount++;

	return status;
}


static void
uninit_driver(void* cookie)
{
	if (--sAttachedCount == 0)
		sPS2->uninit();
}


module_dependency module_dependencies[] = {
	{B_DEVICE_MANAGER_MODULE_NAME, (module_info**)&sDeviceManager},
	{B_PS2_MODULE_NAME, (module_info**)&sPS2},
	{}
};


static driver_module_info sPS2HIDDriver = {
	{
		PS2_HID_DRIVER_MODULE_NAME,
		0,
		NULL
	},

	supports_device,
	register_device,
	init_driver,
	uninit_driver,
	NULL,	// register_child_devices
	NULL,	// rescan_child_devices
	NULL,	// device_removed
};


module_info* modules[] = {
	(module_info*)&sPS2HIDDriver,
	NULL
};
