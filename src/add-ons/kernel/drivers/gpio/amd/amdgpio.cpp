/*
 * Copyright 2026, Jérôme Duval, jerome.duval@gmail.com.
 * Distributed under the terms of the MIT license.
 */
/*
 * Copyright (c) 2016 Mark Kettenis
 * Copyright (c) 2019 James Hastings
 *
 * Permission to use, copy, modify, and distribute this software for any
 * purpose with or without fee is hereby granted, provided that the above
 * copyright notice and this permission notice appear in all copies.
 *
 * THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
 * WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
 * ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
 * WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
 * ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
 * OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
 */


#include <ACPI.h>
#include <Drivers.h>
#include <Errors.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <gpio.h>
#include <kernel.h>
#include <arch/int.h>


extern "C" {
#	include "acpi.h"
}


#define AMDGPIO_CONF_LEVEL		0x00000100
#define AMDGPIO_CONF_ACTLO		0x00000200
#define AMDGPIO_CONF_ACTBOTH		0x00000400
#define AMDGPIO_CONF_MASK		0x00000600
#define AMDGPIO_CONF_INT_EN		0x00000800
#define AMDGPIO_CONF_INT_MASK		0x00001000
#define AMDGPIO_CONF_RXSTATE		0x00010000
#define AMDGPIO_CONF_TXSTATE		0x00400000
#define AMDGPIO_CONF_TXSTATE_EN		0x00800000
#define AMDGPIO_CONF_INT_STS		0x10000000
#define AMDGPIO_IRQ_MASTER_EOI		0x20000000
#define AMDGPIO_IRQ_BITS		46
#define AMDGPIO_IRQ_PINS		4

#define AMDGPIO_IRQ_MASTER		0xfc
#define AMDGPIO_IRQ_STS			0x2f8


struct amdgpio_crs {
	uint32	irq;
    interrupt_trigger_mode	irq_triggering;
	interrupt_trigger_polarity	irq_polarity;
	uint8	irq_shareable;

	uint32	addr_bas;
	uint32	addr_len;
};

struct amdgpio_pincfg {
	/* Modeled after pchgpio but we only have one value to save/restore */
	uint32_t	pin_cfg;
};

struct amdgpio_intrhand {
	int (*ih_func)(void*);
	void* ih_arg;
};

struct amdgpio_device;

struct amdgpio_driver_cookie {
	device_node*				node;
	acpi_device_module_info*	acpi;
	acpi_device					acpi_cookie;

	struct amdgpio_crs			crs;
	const struct amdgpio_device* sc_device;

	area_id registersArea;
	addr_t registers;

	int 						npins;
	struct amdgpio_pincfg*		pin_cfg;
	struct amdgpio_intrhand*	pin_ih;
	uint32						irq;
};


struct amdgpio_device_cookie {
	amdgpio_driver_cookie*		driver_cookie;
};


#define AMDGPIO_DRIVER_NAME "drivers/gpio/amd_gpio/driver_v1"
#define AMDGPIO_DEVICE_NAME "drivers/gpio/amd_gpio/device_v1"
#define AMDGPIO_DEVICE_PRETTY_NAME "AMD GPIO Device"

#define write32(address, data) (*((volatile uint32*)(address)) = (data))
#define read32(address) (*((volatile uint32*)(address)))
#define KASSERT(x)


const char* amdgpio_hids[] = {
	"AMDI0030",
	"AMD0030",
	NULL
};


#define TRACE_AMDGPIO
#ifdef TRACE_AMDGPIO
#undef TRACE
#	define TRACE(x...) dprintf("amdgpio: " x)
#else
#	define TRACE(x...)
#endif
#define ERROR(x...) dprintf("amdgpio: " x)


static device_manager_info *sDeviceManager;


static acpi_status
amdgpio_scan_parse_callback(ACPI_RESOURCE* res, void* context)
{
	struct amdgpio_crs* crs = (struct amdgpio_crs*)context;

	if (res->Type == ACPI_RESOURCE_TYPE_IRQ) {
		crs->irq = res->Data.Irq.Interrupts[0];
		crs->irq_triggering = (res->Data.Irq.Triggering != ACPI_EDGE_SENSITIVE)
			 ? B_LEVEL_TRIGGERED : B_EDGE_TRIGGERED;
		crs->irq_polarity = (res->Data.Irq.Polarity != ACPI_ACTIVE_LOW)
			? B_HIGH_ACTIVE_POLARITY : B_LOW_ACTIVE_POLARITY ;
		crs->irq_shareable = res->Data.Irq.Shareable;
	} else if (res->Type == ACPI_RESOURCE_TYPE_EXTENDED_IRQ) {
		crs->irq = res->Data.ExtendedIrq.Interrupts[0];
		crs->irq_triggering = (res->Data.ExtendedIrq.Triggering != ACPI_EDGE_SENSITIVE)
			? B_LEVEL_TRIGGERED : B_EDGE_TRIGGERED ;
		crs->irq_polarity = (res->Data.ExtendedIrq.Polarity != ACPI_ACTIVE_LOW)
			? B_HIGH_ACTIVE_POLARITY : B_LOW_ACTIVE_POLARITY ;
		crs->irq_shareable = res->Data.ExtendedIrq.Shareable;
	} else if (res->Type == ACPI_RESOURCE_TYPE_FIXED_MEMORY32 && crs->addr_bas == 0) {
		crs->addr_bas = res->Data.FixedMemory32.Address;
		crs->addr_len = res->Data.FixedMemory32.AddressLength;
	}

	return B_OK;
}


// pragma mark: - gpio API


int
amdgpio_read_pin(void* cookie, int pin)
{
	amdgpio_device_cookie* device = (amdgpio_device_cookie*)cookie;
	amdgpio_driver_cookie* sc = device->driver_cookie;
	uint32_t reg;

	reg = read32(sc->registers + pin * 4);

	return !!(reg & AMDGPIO_CONF_RXSTATE);
}


void
amdgpio_write_pin(void* cookie, int pin, int value)
{
	amdgpio_device_cookie* device = (amdgpio_device_cookie*)cookie;
	amdgpio_driver_cookie* sc = device->driver_cookie;
	uint32_t reg;

	reg = read32(sc->registers + pin * 4);
	reg |= AMDGPIO_CONF_TXSTATE_EN;
	if (value)
		reg |= AMDGPIO_CONF_TXSTATE;
	else
		reg &= ~AMDGPIO_CONF_TXSTATE;
	write32(sc->registers + pin * 4, reg);
}


void
amdgpio_intr_establish(void* cookie, int pin, int flags, int level,
    int (*func)(void* ), void* arg)
{
	amdgpio_device_cookie* device = (amdgpio_device_cookie*)cookie;
	amdgpio_driver_cookie* sc = device->driver_cookie;
	uint32_t reg;

	KASSERT(pin >= 0 && pin != 63 && pin < sc->npins);

	sc->pin_ih[pin].ih_func = func;
	sc->pin_ih[pin].ih_arg = arg;

	reg = read32(sc->registers + pin * 4);
	reg &= ~(AMDGPIO_CONF_MASK | AMDGPIO_CONF_LEVEL |
	    AMDGPIO_CONF_TXSTATE_EN);
	if ((flags & LR_GPIO_MODE) == 0)
		reg |= AMDGPIO_CONF_LEVEL;
	if ((flags & LR_GPIO_POLARITY) == LR_GPIO_ACTLO)
		reg |= AMDGPIO_CONF_ACTLO;
	if ((flags & LR_GPIO_POLARITY) == LR_GPIO_ACTBOTH)
		reg |= AMDGPIO_CONF_ACTBOTH;
	reg |= (AMDGPIO_CONF_INT_MASK | AMDGPIO_CONF_INT_EN);
	write32(sc->registers + pin * 4, reg);
}


void
amdgpio_intr_enable(void* cookie, int pin)
{
	amdgpio_device_cookie* device = (amdgpio_device_cookie*)cookie;
	amdgpio_driver_cookie* sc = device->driver_cookie;
	uint32_t reg;

	KASSERT(pin >= 0 && pin != 63 && pin < sc->npins);

	reg = read32(sc->registers + pin * 4);
	reg |= (AMDGPIO_CONF_INT_MASK | AMDGPIO_CONF_INT_EN);
	write32(sc->registers + pin * 4, reg);
}


void
amdgpio_intr_disable(void* cookie, int pin)
{
	amdgpio_device_cookie* device = (amdgpio_device_cookie*)cookie;
	amdgpio_driver_cookie* sc = device->driver_cookie;
	uint32_t reg;

	KASSERT(pin >= 0 && pin != 63 && pin < sc->npins);

	reg = read32(sc->registers + pin * 4);
	reg &= ~(AMDGPIO_CONF_INT_MASK | AMDGPIO_CONF_INT_EN);
	write32(sc->registers + pin * 4, reg);
}


int
amdgpio_pin_intr(struct amdgpio_driver_cookie* sc, int pin)
{
	uint32_t reg;
	int rc = 0;

	reg = read32(sc->registers + pin * 4);
	if (reg & AMDGPIO_CONF_INT_STS) {
		if (sc->pin_ih[pin].ih_func) {
			cpu_status state = disable_interrupts();
			sc->pin_ih[pin].ih_func(sc->pin_ih[pin].ih_arg);
			restore_interrupts(state);

			/* Clear interrupt */
			reg = read32(sc->registers + pin * 4);
			write32(sc->registers + pin * 4, reg);
			rc = 1;
		} else {
			/* Mask unhandled interrupt */
			reg &= ~(AMDGPIO_CONF_INT_MASK | AMDGPIO_CONF_INT_EN);
			write32(sc->registers + pin * 4, reg);
		}
	}

	return rc;
}


static int32
amdgpio_intr(void* arg)
{
	amdgpio_driver_cookie* sc = (amdgpio_driver_cookie*)arg;
	uint64_t status;
	uint32_t reg;
	int rc = 0, pin = 0;
	int i, j;

	status = read32(sc->registers + AMDGPIO_IRQ_STS + 4);
	status <<= 32;
	status |= read32(sc->registers + AMDGPIO_IRQ_STS);

	/* One status bit for every four pins */
	for (i = 0; i < AMDGPIO_IRQ_BITS; i++, pin += 4) {
		if (status & (1ULL << i)) {
			for (j = 0; j < AMDGPIO_IRQ_PINS; j++) {
				if (amdgpio_pin_intr(sc, pin + j))
					rc = 1;
			}
		}
	}

	/* Signal end of interrupt */
	reg = read32(sc->registers + AMDGPIO_IRQ_MASTER);
	reg |= AMDGPIO_IRQ_MASTER_EOI;
	write32(sc->registers + AMDGPIO_IRQ_MASTER, reg);

	return rc;
}


//	#pragma mark - device module API


static status_t
amdgpio_init_device(device_node* node, void** cookie)
{
	amdgpio_driver_cookie* driver;
	{
		device_node* parent = sDeviceManager->get_parent_node(node);
		sDeviceManager->get_driver(parent, NULL, (void**)&driver);
		sDeviceManager->put_node(parent);
	}

	amdgpio_device_cookie* device = new amdgpio_device_cookie;
	device->driver_cookie = driver;
	*cookie = device;
	return B_OK;
}


static void
amdgpio_uninit_device(void* _cookie)
{
	amdgpio_device_cookie* device = (amdgpio_device_cookie*)_cookie;
	delete(device);
}


//	#pragma mark - driver module API


static float
amdgpio_support(device_node* parent)
{
	// make sure parent is really the ACPI bus manager
	const char* bus;
	if (sDeviceManager->get_attr_string(parent, B_DEVICE_BUS, &bus, false))
		return -1;

	if (strcmp(bus, "acpi"))
		return 0.0;

	// check whether it's really a device
	uint32 device_type;
	if (sDeviceManager->get_attr_uint32(parent, ACPI_DEVICE_TYPE_ITEM,
			&device_type, false) != B_OK
		|| device_type != ACPI_TYPE_DEVICE) {
		return 0.0;
	}

	// check whether it's a amd gpio device
	const char* name;
	if (sDeviceManager->get_attr_string(parent, ACPI_DEVICE_HID_ITEM, &name,
		false) != B_OK) {
		return 0.0;
	}

	size_t device = 0;

	while (amdgpio_hids[device] != NULL) {
		if (strcmp(name, amdgpio_hids[device]) == 0) {
			TRACE("AMD GPIO device found! name %s\n", name);
			return 0.6f;
		}
		device++;
	}

	return 0.0;
}


static status_t
amdgpio_register_device(device_node* node)
{
	device_attr attrs[] = {
		{ B_DEVICE_PRETTY_NAME, B_STRING_TYPE, { .string = "AMD GPIO" }},
		{ NULL }
	};

	return sDeviceManager->register_node(node, AMDGPIO_DRIVER_NAME, attrs,
		NULL, NULL);
}


static status_t
amdgpio_init_driver(device_node* node, void** driverCookie)
{
	amdgpio_driver_cookie* device =
		(amdgpio_driver_cookie*)calloc(1, sizeof(amdgpio_driver_cookie));
	if (device == NULL)
		return B_NO_MEMORY;

	*driverCookie = device;

	device->node = node;

	const char* hid;
	device_node* parent = sDeviceManager->get_parent_node(node);
	sDeviceManager->get_attr_string(parent, ACPI_DEVICE_HID_ITEM, &hid, false);
	sDeviceManager->get_driver(parent, (driver_module_info**)&device->acpi,
		(void**)&device->acpi_cookie);

#ifdef TRACE_AMDGPIO
	const char* device_path;
	if (sDeviceManager->get_attr_string(parent, ACPI_DEVICE_PATH_ITEM,
		&device_path, false) == B_OK) {
		TRACE("amdgpio_init_driver %s\n", device_path);
	}
#endif
	sDeviceManager->put_node(parent);

	acpi_data buffer = {ACPI_ALLOCATE_BUFFER, NULL};
	status_t status = device->acpi->evaluate_method(device->acpi_cookie, (ACPI_STRING)"_UID", NULL, &buffer);
	if (status != B_OK) {
		ERROR("Error while evaluating _reg method\n");
		free(device);
		return status;
	}
	acpi_object_type* object = (acpi_object_type*)buffer.pointer;
	if (object->object_type != ACPI_TYPE_INTEGER) {
		ERROR("Error by _reg return type\n");
		free(device);
		return status;
	}
	int64_t uid = object->integer.integer;
	free(object);

	switch (uid) {
	case 0:
		device->npins = 184;
		break;
	default:
		break;
	}

	// find resources
	status = device->acpi->walk_resources(device->acpi_cookie, (ACPI_STRING)"_CRS",
		amdgpio_scan_parse_callback, &device->crs);
	if (status != B_OK) {
		ERROR("Error while getting configuring device\n");
		free(device);
		return status;
	}
	if (device->crs.addr_bas == 0 || device->crs.irq == 0) {
		TRACE("skipping non configured device\n");
		free(device);
		return B_BAD_VALUE;
	}

	device->registersArea = map_physical_memory("AMDGPIO memory mapped registers",
		device->crs.addr_bas, device->crs.addr_len, B_ANY_KERNEL_ADDRESS,
		B_KERNEL_READ_AREA | B_KERNEL_WRITE_AREA,
		(void**)&device->registers);
	if (device->registersArea < B_OK) {
		status = device->registersArea;
		goto err;
	}

	TRACE("found a configured device, finding our model\n");

	device->pin_cfg = (amdgpio_pincfg*)calloc(device->npins, sizeof(*device->pin_cfg));
	device->pin_ih = (amdgpio_intrhand*)calloc(device->npins, sizeof(*device->pin_ih));
	if (device->pin_cfg == NULL || device->pin_ih == NULL) {
		status = B_NO_MEMORY;
		goto err;
	}

	arch_int_configure_io_interrupt(device->crs.irq, device->crs.irq_triggering,
			device->crs.irq_polarity);

	// install interrupt handler
	status = install_io_interrupt_handler(device->crs.irq, (interrupt_handler)amdgpio_intr, device, 0);
	if (status != B_OK) {
		ERROR("install interrupt handler failed\n");
		goto err;
	}
	device->irq = device->crs.irq;

	return status;

err:
	free(device->pin_ih);
	free(device->pin_cfg);
	delete_area(device->registersArea);
	device->registersArea = -1;
	return status;
}


static void
amdgpio_uninit_driver(void *driverCookie)
{
	TRACE("amdgpio_uninit_driver\n");
	amdgpio_driver_cookie* device = (amdgpio_driver_cookie*)driverCookie;

	remove_io_interrupt_handler(device->irq, (interrupt_handler)amdgpio_intr, device);

	free(device);
}


static status_t
amdgpio_register_child_devices(void* cookie)
{
	amdgpio_driver_cookie* device = (amdgpio_driver_cookie*)cookie;

	device_attr attrs[] = {
		{ B_DEVICE_PRETTY_NAME, B_STRING_TYPE, { .string = AMDGPIO_DEVICE_PRETTY_NAME }},
		{ NULL }
	};

	return sDeviceManager->register_node(device->node, AMDGPIO_DEVICE_NAME, attrs, NULL, NULL);
}




module_dependency module_dependencies[] = {
	{ B_DEVICE_MANAGER_MODULE_NAME, (module_info**)&sDeviceManager },
	{}
};


driver_module_info amdgpio_driver_module = {
	{
		AMDGPIO_DRIVER_NAME,
		0,
		NULL
	},

	amdgpio_support,
	amdgpio_register_device,
	amdgpio_init_driver,
	amdgpio_uninit_driver,
	amdgpio_register_child_devices,
	NULL,	// rescan
	NULL,	// removed
};


gpio_device_interface amdgpio_device_module = {
	{
		{
			AMDGPIO_DEVICE_NAME,
			0,
			NULL
		},
		NULL,	// supported devices
		NULL,	// register node
		amdgpio_init_device,
		amdgpio_uninit_device,
		NULL,	// register child devices
		NULL,	// rescan
		NULL,
	},

	amdgpio_read_pin,
	amdgpio_write_pin,
	amdgpio_intr_establish,
	amdgpio_intr_enable,
	amdgpio_intr_disable
};

module_info* modules[] = {
	(module_info*)&amdgpio_driver_module,
	(module_info*)&amdgpio_device_module,
	NULL
};
