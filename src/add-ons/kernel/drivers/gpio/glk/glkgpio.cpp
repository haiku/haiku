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

#define GLKGPIO_CONF_TXSTATE	0x00000001
#define GLKGPIO_CONF_RXSTATE	0x00000002
#define GLKGPIO_CONF_RXINV	0x00800000
#define GLKGPIO_CONF_RXEV_EDGE	0x02000000
#define GLKGPIO_CONF_RXEV_ZERO	0x04000000
#define GLKGPIO_CONF_RXEV_MASK	0x06000000

#define GLKGPIO_IRQ_STS		0x100
#define GLKGPIO_IRQ_EN		0x110
#define GLKGPIO_PAD_CFG0	0x600


struct glkgpio_crs {
	uint32	irq;
	interrupt_trigger_mode	irq_triggering;
	interrupt_trigger_polarity	irq_polarity;
	uint8	irq_shareable;

	uint32	addr_bas;
	uint32	addr_len;
};

struct glkgpio_intrhand {
	int (*ih_func)(void*);
	void* ih_arg;
};

struct glkgpio_driver_cookie {
	device_node*				node;
	acpi_device_module_info*	acpi;
	acpi_device					acpi_cookie;

	struct glkgpio_crs			crs;

	area_id						registersArea;
	addr_t						registers;

	int 						sc_npins;

	struct glkgpio_intrhand*	sc_pin_ih;
	uint32						irq;
};


struct glkgpio_device_cookie {
	glkgpio_driver_cookie*		driver_cookie;
};


#define GLKGPIO_DRIVER_NAME "drivers/gpio/glk_gpio/driver_v1"
#define GLKGPIO_DEVICE_NAME "drivers/gpio/glk_gpio/device_v1"
#define GLKGPIO_DEVICE_PRETTY_NAME "GLK GPIO Device"

#define write32(address, data) (*((volatile uint32*)(address)) = (data))
#define read32(address) (*((volatile uint32*)(address)))
#define KASSERT(x)


const char* glkgpio_hids[] = {
	"INT3453",
	NULL
};


#define TRACE_GLKGPIO
#ifdef TRACE_GLKGPIO
#	define TRACE(x...) dprintf("glkgpio: " x)
#else
#	define TRACE(x...)
#endif
#define ERROR(x...) dprintf("glkgpio: " x)


static device_manager_info* sDeviceManager;


static acpi_status
glkgpio_scan_parse_callback(ACPI_RESOURCE* res, void* context)
{
	struct glkgpio_crs* crs = (struct glkgpio_crs*)context;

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


static int
glkgpio_read_pin(void* cookie, int pin)
{
	glkgpio_device_cookie* device = (glkgpio_device_cookie*)cookie;
	glkgpio_driver_cookie* sc = device->driver_cookie;
	uint32_t reg;

	reg = read32(sc->registers + GLKGPIO_PAD_CFG0 + pin * 16);

	return !!(reg & GLKGPIO_CONF_RXSTATE);
}


static void
glkgpio_write_pin(void* cookie, int pin, int value)
{
	glkgpio_device_cookie* device = (glkgpio_device_cookie*)cookie;
	glkgpio_driver_cookie* sc = device->driver_cookie;
	uint32_t reg;

	reg = read32(sc->registers + GLKGPIO_PAD_CFG0 + pin * 16);
	if (value)
		reg |= GLKGPIO_CONF_TXSTATE;
	else
		reg &= ~GLKGPIO_CONF_TXSTATE;
	write32(sc->registers + GLKGPIO_PAD_CFG0 + pin * 16, reg);
}


static void
glkgpio_intr_establish(void* cookie, int pin, int flags, int level,
    int (*func)(void*), void* arg)
{
	TRACE("glkgpio_intr_establish %d\n", pin);
	glkgpio_device_cookie* device = (glkgpio_device_cookie*)cookie;
	glkgpio_driver_cookie* sc = device->driver_cookie;
	uint32_t reg;

	KASSERT(pin >= 0 && pin < sc->sc_npins);

	sc->sc_pin_ih[pin].ih_func = func;
	sc->sc_pin_ih[pin].ih_arg = arg;
	//sc->sc_pin_ih[pin].ih_ipl = level & ~IPL_WAKEUP;

	reg = read32(sc->registers + GLKGPIO_PAD_CFG0 + pin * 16);
	reg &= ~(GLKGPIO_CONF_RXEV_MASK | GLKGPIO_CONF_RXINV);
	if ((flags & LR_GPIO_MODE) == 1)
		reg |= GLKGPIO_CONF_RXEV_EDGE;
	if ((flags & LR_GPIO_POLARITY) == LR_GPIO_ACTLO)
		reg |= GLKGPIO_CONF_RXINV;
	if ((flags & LR_GPIO_POLARITY) == LR_GPIO_ACTBOTH)
		reg |= GLKGPIO_CONF_RXEV_EDGE | GLKGPIO_CONF_RXEV_ZERO;
	write32(sc->registers + GLKGPIO_PAD_CFG0 + pin * 16, reg);

	reg = read32(sc->registers + GLKGPIO_IRQ_EN + (pin / 32) * 4);
	reg |= (1 << (pin % 32));
	write32(sc->registers + GLKGPIO_IRQ_EN + (pin / 32) * 4, reg);
}


static void
glkgpio_intr_enable(void* cookie, int pin)
{
	glkgpio_device_cookie* device = (glkgpio_device_cookie*)cookie;
	glkgpio_driver_cookie* sc = device->driver_cookie;
	uint32_t reg;

	KASSERT(pin >= 0 && pin < sc->sc_npins);

	reg = read32(sc->registers + GLKGPIO_IRQ_EN + (pin / 32) * 4);
	reg |= (1 << (pin % 32));
	write32(sc->registers + GLKGPIO_IRQ_EN + (pin / 32) * 4, reg);
}


static void
glkgpio_intr_disable(void* cookie, int pin)
{
	glkgpio_device_cookie* device = (glkgpio_device_cookie*)cookie;
	glkgpio_driver_cookie* sc = device->driver_cookie;
	uint32_t reg;

	KASSERT(pin >= 0 && pin < sc->sc_npins);

	reg = read32(sc->registers + GLKGPIO_IRQ_EN + (pin / 32) * 4);
	reg &= ~(1 << (pin % 32));
	write32(sc->registers + GLKGPIO_IRQ_EN + (pin / 32) * 4, reg);
}


static int32
glkgpio_intr(void* arg)
{
	glkgpio_driver_cookie* sc = (glkgpio_driver_cookie*)arg;
	struct glkgpio_intrhand *ih;
	uint32_t status = 0, enable;
	int rc = 0;
	int pin;

	for (pin = 0; pin < sc->sc_npins; pin++) {
		if (pin % 32 == 0) {
			status = read32(sc->registers + GLKGPIO_IRQ_STS + (pin / 32) * 4);
			write32(sc->registers + GLKGPIO_IRQ_STS + (pin / 32) * 4, status);
			enable = read32(sc->registers + GLKGPIO_IRQ_EN + (pin / 32) * 4);
			status &= enable;
		}
		if (status & (1 << (pin % 32))) {
			ih = &sc->sc_pin_ih[pin];
			if (ih->ih_func) {
				cpu_status state = disable_interrupts();
				ih->ih_func(ih->ih_arg);
				restore_interrupts(state);
			}
			rc = 1;
		}
	}
	return rc;
}


//	#pragma mark - device module API


static status_t
glkgpio_init_device(device_node* node, void** cookie)
{
	glkgpio_driver_cookie* driver;
	{
		device_node* parent = sDeviceManager->get_parent_node(node);
		sDeviceManager->get_driver(parent, NULL, (void**)&driver);
		sDeviceManager->put_node(parent);
	}

	glkgpio_device_cookie* device = new glkgpio_device_cookie;
	device->driver_cookie = driver;
	*cookie = device;
	return B_OK;
}


static void
glkgpio_uninit_device(void* _cookie)
{
	glkgpio_device_cookie* device = (glkgpio_device_cookie*)_cookie;
	free(device);
}


//	#pragma mark - driver module API


static float
glkgpio_support(device_node* parent)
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

	// check whether it's a pch gpio device
	const char* name;
	if (sDeviceManager->get_attr_string(parent, ACPI_DEVICE_HID_ITEM, &name,
		false) != B_OK) {
		return 0.0;
	}

	size_t device = 0;

	while (glkgpio_hids[device] != NULL) {
		if (strcmp(name, glkgpio_hids[device]) == 0) {
			TRACE("GLK I2C device found! name %s\n", name);
			return 0.6f;
		}
		device++;
	}

	return 0.0;
}


static status_t
glkgpio_register_device(device_node* node)
{
	device_attr attrs[] = {
		{ B_DEVICE_PRETTY_NAME, B_STRING_TYPE, { .string = "GLK GPIO" }},
		{ NULL }
	};

	return sDeviceManager->register_node(node, GLKGPIO_DRIVER_NAME, attrs,
		NULL, NULL);
}


static status_t
glkgpio_init_driver(device_node* node, void** driverCookie)
{
	glkgpio_driver_cookie* device =
		(glkgpio_driver_cookie*)calloc(1, sizeof(glkgpio_driver_cookie));
	if (device == NULL)
		return B_NO_MEMORY;

	*driverCookie = device;

	device->node = node;

	const char* hid;
	device_node* parent = sDeviceManager->get_parent_node(node);
	sDeviceManager->get_attr_string(parent, ACPI_DEVICE_HID_ITEM, &hid, false);
	sDeviceManager->get_driver(parent, (driver_module_info**)&device->acpi,
		(void**)&device->acpi_cookie);

#ifdef TRACE_GLKGPIO
	const char* device_path;
	if (sDeviceManager->get_attr_string(parent, ACPI_DEVICE_PATH_ITEM,
		&device_path, false) == B_OK) {
		TRACE("glkgpio_init_driver %s\n", device_path);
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
		case 1:
		case 2:
			device->sc_npins = 80;
			break;
		case 3:
			device->sc_npins = 20;
			break;
		case 4:
			device->sc_npins = 35;
			break;
		default:
			return B_NOT_SUPPORTED;
	}

	// find resources
	status = device->acpi->walk_resources(device->acpi_cookie, (ACPI_STRING)"_CRS",
		glkgpio_scan_parse_callback, &device->crs);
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

	device->registersArea = map_physical_memory("GLKGPIO memory mapped registers",
		device->crs.addr_bas, device->crs.addr_len, B_ANY_KERNEL_ADDRESS,
		B_KERNEL_READ_AREA | B_KERNEL_WRITE_AREA,
		(void**)&device->registers);
	if (device->registersArea < B_OK) {
		status = device->registersArea;
		goto err;
	}

	TRACE("found a configured device, finding our model\n");

	device->sc_pin_ih = (glkgpio_intrhand*)calloc(device->sc_npins, sizeof(*device->sc_pin_ih));
	if (device->sc_pin_ih == NULL) {
		status = B_NO_MEMORY;
		goto err;
	}

	arch_int_configure_io_interrupt(device->crs.irq, device->crs.irq_triggering,
			device->crs.irq_polarity);

	// install interrupt handler
	status = install_io_interrupt_handler(device->crs.irq, (interrupt_handler)glkgpio_intr, device, 0);
	if (status != B_OK) {
		ERROR("install interrupt handler failed\n");
		goto err;
	}
	device->irq = device->crs.irq;

	return status;

err:
	free(device->sc_pin_ih);
	delete_area(device->registersArea);
	device->registersArea = -1;
	return status;
}


static void
glkgpio_uninit_driver(void* driverCookie)
{
	TRACE("glkgpio_uninit_driver\n");
	glkgpio_driver_cookie* device = (glkgpio_driver_cookie*)driverCookie;

	remove_io_interrupt_handler(device->irq, (interrupt_handler)glkgpio_intr, device);

	free(device);
}


static status_t
glkgpio_register_child_devices(void* cookie)
{
	glkgpio_driver_cookie* device = (glkgpio_driver_cookie*)cookie;

	device_attr attrs[] = {
		{ B_DEVICE_PRETTY_NAME, B_STRING_TYPE, { .string = GLKGPIO_DEVICE_PRETTY_NAME }},
		{ NULL }
	};

	return sDeviceManager->register_node(device->node, GLKGPIO_DEVICE_NAME, attrs, NULL, NULL);
}


module_dependency module_dependencies[] = {
	{ B_DEVICE_MANAGER_MODULE_NAME, (module_info**)&sDeviceManager },
	{}
};


driver_module_info glkgpio_driver_module = {
	{
		GLKGPIO_DRIVER_NAME,
		0,
		NULL
	},

	glkgpio_support,
	glkgpio_register_device,
	glkgpio_init_driver,
	glkgpio_uninit_driver,
	glkgpio_register_child_devices,
	NULL,	// rescan
	NULL,	// removed
};


gpio_device_interface glkgpio_device_module = {
	{
		{
			GLKGPIO_DEVICE_NAME,
			0,
			NULL
		},
		NULL,	// supported devices
		NULL,	// register node
		glkgpio_init_device,
		glkgpio_uninit_device,
		NULL,	// register child devices
		NULL,	// rescan
		NULL,
	},

	glkgpio_read_pin,
	glkgpio_write_pin,
	glkgpio_intr_establish,
	glkgpio_intr_enable,
	glkgpio_intr_disable
};

module_info* modules[] = {
	(module_info*)&glkgpio_driver_module,
	(module_info*)&glkgpio_device_module,
	NULL
};
