/*
 * Copyright 2026, SED4906
 * Distributed under the terms of the MIT license.
 */
/*
 * Copyright (c) 2016 Mark Kettenis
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

#include <arch/int.h>
#include <gpio.h>
#include <kernel.h>

extern "C" {
#include "acpi.h"
}

#define CHVGPIO_INTERRUPT_STATUS	0x0300
#define CHVGPIO_INTERRUPT_MASK		0x0380
#define CHVGPIO_PAD_CFG0		0x4400
#define CHVGPIO_PAD_CFG1		0x4404

#define CHVGPIO_PAD_CFG0_GPIORXSTATE		0x00000001
#define CHVGPIO_PAD_CFG0_GPIOTXSTATE		0x00000002
#define CHVGPIO_PAD_CFG0_INTSEL_MASK		0xf0000000
#define CHVGPIO_PAD_CFG0_INTSEL_SHIFT		28

#define CHVGPIO_PAD_CFG1_INTWAKECFG_MASK	0x00000007
#define CHVGPIO_PAD_CFG1_INTWAKECFG_FALLING	0x00000001
#define CHVGPIO_PAD_CFG1_INTWAKECFG_RISING	0x00000002
#define CHVGPIO_PAD_CFG1_INTWAKECFG_BOTH	0x00000003
#define CHVGPIO_PAD_CFG1_INTWAKECFG_LEVEL	0x00000004
#define CHVGPIO_PAD_CFG1_INVRXTX_MASK		0x000000f0
#define CHVGPIO_PAD_CFG1_INVRXTX_RXDATA		0x00000040

/* OEM defined RegionSpace. */
#define CHVGPIO_REGIONSPACE_BASE	0x90


struct chvgpio_crs {
	uint32	irq;
	interrupt_trigger_mode	irq_triggering;
	interrupt_trigger_polarity	irq_polarity;
	uint8	irq_shareable;

	uint32	addr_bas;
	uint32	addr_len;
};

struct chvgpio_intrhand {
	int (*ih_func)(void *);
	void *ih_arg;
};

struct chvgpio_driver_cookie {
	device_node*				node;
	acpi_device_module_info*	acpi;
	acpi_device					acpi_cookie;

	struct chvgpio_crs			crs;

	area_id registersArea;
	addr_t registers;

	const int* 					sc_pins;
	int							sc_npins;
	int							sc_ngroups;

	struct chvgpio_intrhand*	sc_pin_ih;
	uint32						irq;
};


struct chvgpio_device_cookie {
	chvgpio_driver_cookie*		driver_cookie;
};


#define CHVGPIO_DRIVER_NAME "drivers/gpio/chv_gpio/driver_v1"
#define CHVGPIO_DEVICE_NAME "drivers/gpio/chv_gpio/device_v1"
#define CHVGPIO_DEVICE_PRETTY_NAME "CHV GPIO Device"

#define write32(address, data) (*((volatile uint32*)(address)) = (data))
#define read32(address) (*((volatile uint32*)(address)))
#define KASSERT(x)


const char* chvgpio_hids[] = {
	"INT33FF",
	NULL
};


#define TRACE_CHVGPIO
#ifdef TRACE_CHVGPIO
#define TRACE(x...) dprintf("chvgpio: " x)
#else
#define TRACE(x...)
#endif
#define ERROR(x...) dprintf("chvgpio: " x)


static device_manager_info* sDeviceManager;


static acpi_status
chvgpio_scan_parse_callback(ACPI_RESOURCE* res, void* context)
{
	struct chvgpio_crs* crs = (struct chvgpio_crs*)context;

	if (res->Type == ACPI_RESOURCE_TYPE_IRQ) {
		crs->irq = res->Data.Irq.Interrupts[0];
		crs->irq_triggering = (res->Data.Irq.Triggering != ACPI_EDGE_SENSITIVE) ? B_LEVEL_TRIGGERED
			: B_EDGE_TRIGGERED;
		crs->irq_polarity = (res->Data.Irq.Polarity != ACPI_ACTIVE_LOW) ? B_HIGH_ACTIVE_POLARITY
			: B_LOW_ACTIVE_POLARITY ;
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


static inline int
chvgpio_pad_cfg0_offset(int pin)
{
	return (CHVGPIO_PAD_CFG0 + 1024 * (pin / 15) + 8 * (pin % 15));
}


static inline int
chvgpio_read_pad_cfg0(struct chvgpio_driver_cookie *sc, int pin)
{
	return read32(sc->registers + chvgpio_pad_cfg0_offset(pin));
}


static inline void
chvgpio_write_pad_cfg0(struct chvgpio_driver_cookie *sc, int pin, uint32_t val)
{
	write32(sc->registers + chvgpio_pad_cfg0_offset(pin), val);
}


static inline int
chvgpio_read_pad_cfg1(struct chvgpio_driver_cookie *sc, int pin)
{
	return read32(sc->registers + chvgpio_pad_cfg0_offset(pin) + 4);
}


static inline void
chvgpio_write_pad_cfg1(struct chvgpio_driver_cookie *sc, int pin, uint32_t val)
{
	write32(sc->registers + chvgpio_pad_cfg0_offset(pin) + 4, val);
}


const int chv_southwest_pins[] = {
	8, 8, 8, 8, 8, 8, 8, -1
};

const int chv_north_pins[] = {
	9, 13, 12, 12, 13, -1
};

const int chv_east_pins[] = {
	12, 12, -1
};

const int chv_southeast_pins[] = {
	8, 12, 6, 8, 10, 11, -1
};


status_t
chvgpio_check_pin(struct chvgpio_driver_cookie *sc, int pin)
{
	if (pin < 0)
		return B_BAD_VALUE;
	if ((pin / 15) >= sc->sc_ngroups)
		return B_BAD_VALUE;
	if ((pin % 15) >= sc->sc_pins[pin / 15])
		return B_BAD_VALUE;

	return B_OK;
}


int
chvgpio_read_pin(void *cookie, int pin)
{
	struct chvgpio_device_cookie *device = (chvgpio_device_cookie*)cookie;
	struct chvgpio_driver_cookie *sc = device->driver_cookie;
	uint32_t reg;

	KASSERT(chvgpio_check_pin(sc, pin) == 0);

	reg = chvgpio_read_pad_cfg0(sc, pin);
	return (reg & CHVGPIO_PAD_CFG0_GPIORXSTATE);
}


void
chvgpio_write_pin(void *cookie, int pin, int value)
{
	struct chvgpio_device_cookie *device = (chvgpio_device_cookie*)cookie;
	struct chvgpio_driver_cookie *sc = device->driver_cookie;
	uint32_t reg;

	KASSERT(chvgpio_check_pin(sc, pin) == 0);

	reg = chvgpio_read_pad_cfg0(sc, pin);
	if (value)
		reg |= CHVGPIO_PAD_CFG0_GPIOTXSTATE;
	else
		reg &= ~CHVGPIO_PAD_CFG0_GPIOTXSTATE;
	chvgpio_write_pad_cfg0(sc, pin, reg);
}


void
chvgpio_intr_establish(void *cookie, int pin, int flags, int level, int (*func)(void *), void *arg)
{
	TRACE("chvgpio_intr_establish %d\n", pin);
	struct chvgpio_device_cookie *device = (chvgpio_device_cookie*)cookie;
	struct chvgpio_driver_cookie *sc = device->driver_cookie;
	uint32_t reg;
	int line;

	KASSERT(chvgpio_check_pin(sc, pin) == 0);

	reg = chvgpio_read_pad_cfg0(sc, pin);
	reg &= CHVGPIO_PAD_CFG0_INTSEL_MASK;
	line = reg >> CHVGPIO_PAD_CFG0_INTSEL_SHIFT;

	sc->sc_pin_ih[line].ih_func = func;
	sc->sc_pin_ih[line].ih_arg = arg;
	//sc->sc_pin_ih[line].ih_ipl = level & ~IPL_WAKEUP;

	reg = chvgpio_read_pad_cfg1(sc, pin);
	reg &= ~CHVGPIO_PAD_CFG1_INTWAKECFG_MASK;
	reg &= ~CHVGPIO_PAD_CFG1_INVRXTX_MASK;
	switch (flags & (LR_GPIO_MODE | LR_GPIO_POLARITY)) {
		case LR_GPIO_LEVEL | LR_GPIO_ACTLO:
			reg |= CHVGPIO_PAD_CFG1_INVRXTX_RXDATA;
			/* FALLTHROUGH */
			case LR_GPIO_LEVEL | LR_GPIO_ACTHI:
				reg |= CHVGPIO_PAD_CFG1_INTWAKECFG_LEVEL;
				break;
			case LR_GPIO_EDGE | LR_GPIO_ACTLO:
				reg |= CHVGPIO_PAD_CFG1_INTWAKECFG_FALLING;
				break;
			case LR_GPIO_EDGE | LR_GPIO_ACTHI:
				reg |= CHVGPIO_PAD_CFG1_INTWAKECFG_RISING;
				break;
			case LR_GPIO_EDGE | LR_GPIO_ACTBOTH:
				reg |= CHVGPIO_PAD_CFG1_INTWAKECFG_BOTH;
				break;
			default:
				ERROR("unsupported interrupt mode/polarity\n");
				break;
	}
	chvgpio_write_pad_cfg1(sc, pin, reg);

	reg = read32(sc->registers + CHVGPIO_INTERRUPT_MASK);
	write32(sc->registers + CHVGPIO_INTERRUPT_MASK, + reg | (1 << line));
}


void
chvgpio_intr_enable(void *cookie, int pin)
{
	struct chvgpio_device_cookie *device = (chvgpio_device_cookie*)cookie;
	struct chvgpio_driver_cookie *sc = device->driver_cookie;
	uint32_t reg;
	int line;

	KASSERT(chvgpio_check_pin(sc, pin) == 0);

	reg = chvgpio_read_pad_cfg0(sc, pin);
	reg &= CHVGPIO_PAD_CFG0_INTSEL_MASK;
	line = reg >> CHVGPIO_PAD_CFG0_INTSEL_SHIFT;

	reg = read32(sc->registers + CHVGPIO_INTERRUPT_MASK);
	write32(sc->registers + CHVGPIO_INTERRUPT_MASK, reg | (1 << line));
}


void
chvgpio_intr_disable(void *cookie, int pin)
{
	struct chvgpio_device_cookie *device = (chvgpio_device_cookie*)cookie;
	struct chvgpio_driver_cookie *sc = device->driver_cookie;
	uint32_t reg;
	int line;

	KASSERT(chvgpio_check_pin(sc, pin) == 0);

	reg = chvgpio_read_pad_cfg0(sc, pin);
	reg &= CHVGPIO_PAD_CFG0_INTSEL_MASK;
	line = reg >> CHVGPIO_PAD_CFG0_INTSEL_SHIFT;

	reg = read32(sc->registers + CHVGPIO_INTERRUPT_MASK);
	write32(sc->registers + CHVGPIO_INTERRUPT_MASK, reg & ~(1 << line));
}


int
chvgpio_intr(void *arg)
{
	chvgpio_driver_cookie* sc = (chvgpio_driver_cookie*)arg;
	uint32_t reg;
	int rc = 0;
	int line, s;

	reg = read32(sc->registers + CHVGPIO_INTERRUPT_STATUS);
	for (line = 0; line < 16; line++) {
		if ((reg & (1 << line)) == 0)
			continue;

		write32(sc->registers + CHVGPIO_INTERRUPT_STATUS, 1 << line);
		if (sc->sc_pin_ih[line].ih_func) {
			cpu_status state = disable_interrupts();
			sc->sc_pin_ih[line].ih_func(sc->sc_pin_ih[line].ih_arg);
			restore_interrupts(state);
		}
		rc = 1;
	}

	return rc;
}



//	#pragma mark - device module API


static status_t
chvgpio_init_device(device_node* node, void** cookie)
{
	chvgpio_driver_cookie* driver;
	{
		device_node* parent = sDeviceManager->get_parent_node(node);
		sDeviceManager->get_driver(parent, NULL, (void**)&driver);
		sDeviceManager->put_node(parent);
	}

	chvgpio_device_cookie* device = new chvgpio_device_cookie;
	device->driver_cookie = driver;
	*cookie = device;
	return B_OK;
}


static void
chvgpio_uninit_device(void* _cookie)
{
	chvgpio_device_cookie* device = (chvgpio_device_cookie*)_cookie;
	free(device);
}


//	#pragma mark - driver module API


static float
chvgpio_support(device_node* parent)
{
	// make sure parent is really the ACPI bus manager
	const char* bus;
	if (sDeviceManager->get_attr_string(parent, B_DEVICE_BUS, &bus, false))
		return -1;

	if (strcmp(bus, "acpi"))
		return 0.0;

	// check whether it's really a device
	uint32 device_type;
	if (sDeviceManager->get_attr_uint32(parent, ACPI_DEVICE_TYPE_ITEM, &device_type, false) != B_OK
		|| device_type != ACPI_TYPE_DEVICE) {
		return 0.0;
	}

	// check whether it's a chv gpio device
	const char* name;
	if (sDeviceManager->get_attr_string(parent, ACPI_DEVICE_HID_ITEM, &name, false) != B_OK)
		return 0.0;

	size_t device = 0;

	while (chvgpio_hids[device] != NULL) {
		if (strcmp(name, chvgpio_hids[device]) == 0) {
			TRACE("CHV GPIO device found! name %s\n", name);
			return 0.6f;
		}
		device++;
	}

	return 0.0;
}


static status_t
chvgpio_register_device(device_node* node)
{
	device_attr attrs[] = {
		{ B_DEVICE_PRETTY_NAME, B_STRING_TYPE, { .string = "CHV GPIO" }},
		{ NULL }
	};

	return sDeviceManager->register_node(node, CHVGPIO_DRIVER_NAME, attrs,
										 NULL, NULL);
}


static status_t
chvgpio_init_driver(device_node* node, void** driverCookie)
{
	chvgpio_driver_cookie* device =
	(chvgpio_driver_cookie*)calloc(1, sizeof(chvgpio_driver_cookie));
	if (device == NULL)
		return B_NO_MEMORY;

	*driverCookie = device;

	device->node = node;

	const char* hid;
	device_node* parent = sDeviceManager->get_parent_node(node);
	sDeviceManager->get_attr_string(parent, ACPI_DEVICE_HID_ITEM, &hid, false);
	sDeviceManager->get_driver(parent, (driver_module_info**)&device->acpi,
		(void**)&device->acpi_cookie);

#ifdef TRACE_CHVGPIO
	const char* device_path;
	if (sDeviceManager->get_attr_string(parent, ACPI_DEVICE_PATH_ITEM, &device_path, false) == B_OK)
		TRACE("chvgpio_init_driver %s\n", device_path);
#endif
	sDeviceManager->put_node(parent);

	acpi_data buffer = {ACPI_ALLOCATE_BUFFER, NULL};
	status_t status = device->acpi->evaluate_method(device->acpi_cookie, (ACPI_STRING)"_UID", NULL,
		&buffer);
	if (status != B_OK) {
		ERROR("Error while evaluating _UID method\n");
		free(device);
		return status;
	}
	acpi_object_type* object = (acpi_object_type*)buffer.pointer;
	if (object->object_type != ACPI_TYPE_INTEGER) {
		ERROR("Error by _UID return type\n");
		free(device);
		return status;
	}
	int64_t uid = object->integer.integer;
	free(object);

	switch (uid) {
		case 1:
			device->sc_pins = chv_southwest_pins;
			break;
		case 2:
			device->sc_pins = chv_north_pins;
			break;
		case 3:
			device->sc_pins = chv_east_pins;
			break;
		case 4:
			device->sc_pins = chv_southeast_pins;
			break;
		default:
			return B_NOT_SUPPORTED;
	}

	for (int i = 0; device->sc_pins[i] >= 0; i++) {
		device->sc_npins += device->sc_pins[i];
		device->sc_ngroups++;
	}

	// find resources
	status = device->acpi->walk_resources(device->acpi_cookie, (ACPI_STRING)"_CRS",
		chvgpio_scan_parse_callback, &device->crs);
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

	device->registersArea = map_physical_memory("CHVGPIO memory mapped registers",
		device->crs.addr_bas, device->crs.addr_len, B_ANY_KERNEL_ADDRESS,
		B_KERNEL_READ_AREA | B_KERNEL_WRITE_AREA, (void**)&device->registers);
	if (device->registersArea < B_OK) {
		status = device->registersArea;
		goto err;
	}

	TRACE("found a configured device, finding our model\n");

	device->sc_pin_ih = (chvgpio_intrhand*)calloc(device->sc_npins, sizeof(*device->sc_pin_ih));
	if (device->sc_pin_ih == NULL) {
		status = B_NO_MEMORY;
		goto err;
	}

	arch_int_configure_io_interrupt(device->crs.irq, device->crs.irq_triggering,
		device->crs.irq_polarity);

	// install interrupt handler
	status = install_io_interrupt_handler(device->crs.irq, (interrupt_handler)chvgpio_intr, device,
		0);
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
chvgpio_uninit_driver(void* driverCookie)
{
	TRACE("chvgpio_uninit_driver\n");
	chvgpio_driver_cookie* device = (chvgpio_driver_cookie*)driverCookie;

	remove_io_interrupt_handler(device->irq, (interrupt_handler)chvgpio_intr, device);

	free(device);
}


static status_t
chvgpio_register_child_devices(void* cookie)
{
	chvgpio_driver_cookie* device = (chvgpio_driver_cookie*)cookie;

	device_attr attrs[] = {
		{ B_DEVICE_PRETTY_NAME, B_STRING_TYPE, { .string = CHVGPIO_DEVICE_PRETTY_NAME }},
		{ NULL }
	};

	return sDeviceManager->register_node(device->node, CHVGPIO_DEVICE_NAME, attrs, NULL, NULL);
}


module_dependency module_dependencies[] = {
	{ B_DEVICE_MANAGER_MODULE_NAME, (module_info**)&sDeviceManager },
	{}
};

driver_module_info chvgpio_driver_module = {
	{
		CHVGPIO_DRIVER_NAME,
		0,
		NULL
	},

	chvgpio_support,
	chvgpio_register_device,
	chvgpio_init_driver,
	chvgpio_uninit_driver,
	chvgpio_register_child_devices,
	NULL,	// rescan
	NULL,	// removed
};


gpio_device_interface chvgpio_device_module = {
	{
		{
			CHVGPIO_DEVICE_NAME,
			0,
			NULL
		},
		NULL,	// supported devices
		NULL,	// register node
		chvgpio_init_device,
		chvgpio_uninit_device,
		NULL,	// register child devices
		NULL,	// rescan
		NULL,
	},

	chvgpio_read_pin,
	chvgpio_write_pin,
	chvgpio_intr_establish,
	chvgpio_intr_enable,
	chvgpio_intr_disable
};

module_info* modules[] = {
	(module_info*)&chvgpio_driver_module,
	(module_info*)&chvgpio_device_module,
	NULL
};
