/*
 * Copyright 2026, Jérôme Duval, jerome.duval@gmail.com.
 * Distributed under the terms of the MIT license.
 */
/*
 * Copyright (c) 2020 Mark Kettenis
 * Copyright (c) 2020 James Hastings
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

#define INTELGPIO_MAXCOM		1

#define INTELGPIO_CONF_TXSTATE		0x00000001
#define INTELGPIO_CONF_RXSTATE		0x00000002
#define INTELGPIO_CONF_RXINV		0x00800000
#define INTELGPIO_CONF_RXEV_EDGE		0x02000000
#define INTELGPIO_CONF_RXEV_ZERO		0x04000000
#define INTELGPIO_CONF_RXEV_MASK		0x06000000
#define INTELGPIO_CONF_PADRSTCFG_MASK	0xc0000000

#define INTELGPIO_PADBAR		0x00c


// from src/add-ons/kernel/partitioning_systems/gpt/guid.h

typedef struct guid {
        uint32  data1;
        uint16  data2;
        uint16  data3;
        uint8   data4[8];

        inline bool operator==(const guid &other) const;
        inline bool operator!=(const guid &other) const;
} _PACKED guid_t;


inline bool
guid_t::operator==(const guid_t &other) const
{
        return data1 == other.data1
                && data2 == other.data2
                && data3 == other.data3
                && *(uint64 *)data4 == *(uint64 *)other.data4;
}


inline bool
guid_t::operator!=(const guid_t &other) const
{
        return data1 != other.data1
                || data2 != other.data2
                || data3 != other.data3
                || *(uint64 *)data4 != *(uint64 *)other.data4;
}


// device property daffd814-6eba-4d8c-8a91-bc9bbf4aa301
const guid_t propertyGuid = { 0xdaffd814, 0x6eba, 0x4d8c,
	0x8a, 0x91, 0xbc, 0x9b, 0xbf, 0x4a, 0xa3, 0x01};
// hierarchical property dbb8e3e6-5886-4ba6-8795-1319f52a966b
const guid_t hierarchicalGuid = { 0xdbb8e3e6, 0x5886, 0x4ba6,
	0x87, 0x95, 0x13, 0x19, 0xf5, 0x2a, 0x96, 0x6b };


struct intelgpio_crs {
	uint32	irq;
	interrupt_trigger_mode	irq_triggering;
	interrupt_trigger_polarity	irq_polarity;
	uint8	irq_shareable;

	uint64	addr_bas[INTELGPIO_MAXCOM];
	uint64	addr_len[INTELGPIO_MAXCOM];
	uint32	naddr;
};

struct intelgpio_pincfg {
	uint32_t	pad_cfg_dw0;
	uint32_t	pad_cfg_dw1;
	int		gpi_ie;
};

struct intelgpio_intrhand {
	int (*ih_func)(void*);
	void* ih_arg;
};


struct intelgpio_group {
	uint8_t		bar;
	uint8_t		bank;
	uint16_t	base;
	uint16_t	size;
	int16_t		gpiobase;
	char*		groupname;
};

struct intelgpio_device {
	uint16_t	padown_offset;
	uint16_t	padcfglock_offset;
	uint16_t	hostown_offset;
	uint16_t	gpi_is;
	uint16_t	gpi_ie;

	struct intelgpio_group groups[6];
	int		ngroups;
	int		npins;
	int		pad_size;
};

struct intelgpio_driver_cookie {
	device_node*				node;
	acpi_device_module_info*	acpi;
	acpi_device					acpi_cookie;

	struct intelgpio_crs		crs;
	struct intelgpio_device		sc_device;

	area_id registersArea[INTELGPIO_MAXCOM];
	addr_t registers[INTELGPIO_MAXCOM];

	uint16		padbar[INTELGPIO_MAXCOM];
	uint16		padbase[INTELGPIO_MAXCOM];

	int					 		padsize;
	int 						npins;
	struct intelgpio_pincfg*		pin_cfg;
	struct intelgpio_intrhand*	pin_ih;
	uint32						irq;
};


struct intelgpio_device_cookie {
	intelgpio_driver_cookie*		driver_cookie;
};


#define INTELGPIO_DRIVER_NAME "drivers/gpio/intel_platform_gpio/driver_v1"
#define INTELGPIO_DEVICE_NAME "drivers/gpio/intel_platform_gpio/device_v1"
#define INTELGPIO_DEVICE_PRETTY_NAME "Intel Platform GPIO Device"

#define nitems(x)	B_COUNT_OF(x)
#define write32(address, data) (*((volatile uint32*)(address)) = (data))
#define read32(address) (*((volatile uint32*)(address)))
#define KASSERT(x)

const char* intelgpio_hids[] = {
	"INTC105F",
	NULL
};


#define TRACE_INTELGPIO
#ifdef TRACE_INTELGPIO
#	define TRACE(x...) dprintf("intelgpio: " x)
#else
#	define TRACE(x...)
#endif
#define ERROR(x...) dprintf("intelgpio: " x)


static device_manager_info* sDeviceManager;


static acpi_status
intelgpio_scan_parse_callback(ACPI_RESOURCE* res, void* context)
{
	struct intelgpio_crs* crs = (struct intelgpio_crs*)context;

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
	} else if (res->Type == ACPI_RESOURCE_TYPE_FIXED_MEMORY32) {
		crs->addr_bas[crs->naddr] = res->Data.FixedMemory32.Address;
		crs->addr_len[crs->naddr] = res->Data.FixedMemory32.AddressLength;
		crs->naddr++;
	} else if (res->Type == ACPI_RESOURCE_TYPE_ADDRESS64) {
		crs->addr_bas[crs->naddr] = res->Data.Address64.Address.Minimum;
		crs->addr_len[crs->naddr] = res->Data.Address64.Address.AddressLength;
		crs->naddr++;
	}

	return B_OK;
}


static status_t
intelgpio_find_group_from_acpi(intelgpio_driver_cookie* device, uint32 group, const char* path)
{
	acpi_data subBuffer = {ACPI_ALLOCATE_BUFFER, NULL};
	if (device->acpi->evaluate_method(device->acpi_cookie, path, NULL, &subBuffer) != B_OK) {
		ERROR("Method call %s failed\n", path);
		return B_ERROR;
	}

	acpi_object_type* subObject = (acpi_object_type*)subBuffer.pointer;
	if (subObject->object_type != ACPI_TYPE_PACKAGE || (subObject->package.count % 2) != 0) {
		ERROR("Invalid %s package\n", path);
		free(subObject);
		return B_ERROR;
	}
	acpi_object_type *subPointer = subObject->package.objects;
	device->sc_device.groups[group].base = device->sc_device.npins;
	device->sc_device.groups[group].gpiobase = device->sc_device.groups[group].base;
	device->sc_device.groups[group].bank = group;
	for (uint32 k = 0; k < subObject->package.count; k += 2) {
		acpi_object_type *subGuid = &subPointer[k];
		acpi_object_type *subPkg = &subPointer[k + 1];
		if (subGuid->object_type != ACPI_TYPE_BUFFER || subGuid->buffer.length != 16
			|| subPkg->object_type != ACPI_TYPE_PACKAGE) {
			break;
		}
		if (propertyGuid != *(guid_t*)subGuid->buffer.buffer)
			continue;
		for (uint32 l = 0; l < subPkg->package.count; l++) {
			acpi_object_type* subProperty = &subPkg->package.objects[l];
			if (subProperty->object_type != ACPI_TYPE_PACKAGE || subProperty->package.count != 2)
				continue;
			acpi_object_type* subString = &subProperty->package.objects[0];
			acpi_object_type* subValue = &subProperty->package.objects[1];
			if (subString->object_type != ACPI_TYPE_STRING)
				continue;
			if (strcmp("intc-gpio-group-name", subString->string.string) == 0) {
				device->sc_device.groups[group].groupname = strdup(subValue->string.string);
			} else if (strcmp("intc-gpio-pad-count", subString->string.string) == 0) {
				device->sc_device.groups[group].size = subValue->integer.integer;
			}
		}
	}
	free(subObject);
	return B_OK;
}


// pragma mark: - gpio API

static const struct intelgpio_group*
intelgpio_find_group(struct intelgpio_driver_cookie* sc, int pin)
{
	int i, npads;

	for (i = 0; i < sc->sc_device.ngroups; i++) {
		npads = 1 + sc->sc_device.groups[i].size;

		if (pin >= sc->sc_device.groups[i].gpiobase &&
		    pin < sc->sc_device.groups[i].gpiobase + npads)
			return &sc->sc_device.groups[i];
	}
	return NULL;
}


int
intelgpio_read_pin(void* cookie, int pin)
{
	intelgpio_device_cookie* device = (intelgpio_device_cookie*)cookie;
	intelgpio_driver_cookie* sc = device->driver_cookie;
	const struct intelgpio_group* group;
	uint32_t reg;
	uint16_t pad;
	uint8_t bar;

	group = intelgpio_find_group(sc, pin);
	bar = group->bar;
	pad = group->base + (pin - group->gpiobase) - sc->padbase[bar];

	reg = read32(sc->registers[bar] + sc->padbar[bar] + pad * sc->padsize);

	return !!(reg & INTELGPIO_CONF_RXSTATE);
}


void
intelgpio_write_pin(void* cookie, int pin, int value)
{
	intelgpio_device_cookie* device = (intelgpio_device_cookie*)cookie;
	intelgpio_driver_cookie* sc = device->driver_cookie;
	const struct intelgpio_group* group;
	uint32_t reg;
	uint16_t pad;
	uint8_t bar;

	group = intelgpio_find_group(sc, pin);
	bar = group->bar;
	pad = group->base + (pin - group->gpiobase) - sc->padbase[bar];

	reg = read32(sc->registers[bar] + sc->padbar[bar] + pad * sc->padsize);
	if (value)
		reg |= INTELGPIO_CONF_TXSTATE;
	else
		reg &= ~INTELGPIO_CONF_TXSTATE;
	write32(sc->registers[bar] + sc->padbar[bar] + pad * sc->padsize, reg);
}


void
intelgpio_intr_establish(void* cookie, int pin, int flags, int level,
    int (*func)(void*), void* arg)
{
	TRACE("intelgpio_intr_establish %d\n", pin);
	intelgpio_device_cookie* device = (intelgpio_device_cookie*)cookie;
	intelgpio_driver_cookie* sc = device->driver_cookie;
	const struct intelgpio_group* group;
	uint32_t reg;
	uint16_t pad;
	uint8_t bank, bar;

	KASSERT(pin >= 0);

	group = intelgpio_find_group(sc, pin);
	if (group == NULL)
		return;

	bar = group->bar;
	bank = group->bank;
	pad = group->base + (pin - group->gpiobase) - sc->padbase[bar];

	sc->pin_ih[pin].ih_func = func;
	sc->pin_ih[pin].ih_arg = arg;

	reg = read32(sc->registers[bar] + sc->padbar[bar] + pad * sc->padsize);
	reg &= ~(INTELGPIO_CONF_RXEV_MASK | INTELGPIO_CONF_RXINV);
	if ((flags & LR_GPIO_MODE) == 1)
		reg |= INTELGPIO_CONF_RXEV_EDGE;
	if ((flags & LR_GPIO_POLARITY) == LR_GPIO_ACTLO)
		reg |= INTELGPIO_CONF_RXINV;
	if ((flags & LR_GPIO_POLARITY) == LR_GPIO_ACTBOTH)
		reg |= INTELGPIO_CONF_RXEV_EDGE | INTELGPIO_CONF_RXEV_ZERO;
	write32(sc->registers[bar] + sc->padbar[bar] + pad * sc->padsize, reg);

	reg = read32(sc->registers[bar] + sc->sc_device.gpi_ie + bank * 4);
	reg |= (1 << (pin - group->gpiobase));
	write32(sc->registers[bar] + sc->sc_device.gpi_ie + bank * 4, reg);
}


void
intelgpio_intr_enable(void* cookie, int pin)
{
	intelgpio_device_cookie* device = (intelgpio_device_cookie*)cookie;
	intelgpio_driver_cookie* sc = device->driver_cookie;
	const struct intelgpio_group* group;
	uint32_t reg;
	//uint16_t pad;
	uint8_t bank, bar;

	KASSERT(pin >= 0);

	group = intelgpio_find_group(sc, pin);
	if (group == NULL)
		return;

	bar = group->bar;
	bank = group->bank;
	//pad = group->base + (pin - group->gpiobase) - sc->padbase[bar];

	reg = read32(sc->registers[bar] + sc->sc_device.gpi_ie + bank * 4);
	reg |= (1 << (pin - group->gpiobase));
	write32(sc->registers[bar] + sc->sc_device.gpi_ie + bank * 4, reg);
}


void
intelgpio_intr_disable(void* cookie, int pin)
{
	intelgpio_device_cookie* device = (intelgpio_device_cookie*)cookie;
	intelgpio_driver_cookie* sc = device->driver_cookie;
	const struct intelgpio_group* group;
	uint32_t reg;
	//uint16_t pad;
	uint8_t bank, bar;

	KASSERT(pin >= 0);

	group = intelgpio_find_group(sc, pin);
	if (group == NULL)
		return;

	bar = group->bar;
	bank = group->bank;
	//pad = group->base + (pin - group->gpiobase) - sc->padbase[bar];

	reg = read32(sc->registers[bar] + sc->sc_device.gpi_ie + bank * 4);
	reg &= ~(1 << (pin - group->gpiobase));
	write32(sc->registers[bar] + sc->sc_device.gpi_ie + bank * 4, reg);
}


int
intelgpio_intr_handle(intelgpio_driver_cookie* sc, int group, int bit)
{
	uint32_t enable;
	int gpiobase, pin, handled = 0;
	uint8_t bank, bar;

	bar = sc->sc_device.groups[group].bar;
	bank = sc->sc_device.groups[group].bank;
	gpiobase = sc->sc_device.groups[group].gpiobase;

	pin = gpiobase + bit;

	if (sc->pin_ih[pin].ih_func) {
		cpu_status state = disable_interrupts();
		sc->pin_ih[pin].ih_func(sc->pin_ih[pin].ih_arg);
		restore_interrupts(state);
		handled = 1;
	} else {
		/* Mask unhandled interrupt */
		enable = read32(sc->registers[bar] + sc->sc_device.gpi_ie + bank * 4);
		enable &= ~(1 << bit);
		write32(sc->registers[bar] + sc->sc_device.gpi_ie + bank * 4, enable);
	}

	return handled;
}


static int32
intelgpio_intr(void* arg)
{
	intelgpio_driver_cookie* sc = (intelgpio_driver_cookie*)arg;
	uint32_t status, enable;
	int group, bit, handled = 0;
	uint16_t base, size;
	uint8_t bank, bar;

	for (group = 0; group < sc->sc_device.ngroups; group++) {
		bar = sc->sc_device.groups[group].bar;
		bank = sc->sc_device.groups[group].bank;
		base = sc->sc_device.groups[group].base;
		size = sc->sc_device.groups[group].size;

		status = read32(sc->registers[bar] + sc->sc_device.gpi_is + bank * 4);
		write32(sc->registers[bar] + sc->sc_device.gpi_is + bank * 4, status);
		enable = read32(sc->registers[bar] + sc->sc_device.gpi_ie + bank * 4);
		status &= enable;
		if (status == 0)
			continue;

		for (bit = 0; bit <= size; bit++) {
			if (status & (1 << bit))
				handled |= intelgpio_intr_handle(sc, group, bit);
		}
	}

	return handled;
}


//	#pragma mark - device module API


static status_t
intelgpio_init_device(device_node* node, void** cookie)
{
	intelgpio_driver_cookie* driver;
	{
		device_node* parent = sDeviceManager->get_parent_node(node);
		sDeviceManager->get_driver(parent, NULL, (void**)&driver);
		sDeviceManager->put_node(parent);
	}

	intelgpio_device_cookie* device = new intelgpio_device_cookie;
	device->driver_cookie = driver;
	*cookie = device;
	return B_OK;
}


static void
intelgpio_uninit_device(void* _cookie)
{
	intelgpio_device_cookie* device = (intelgpio_device_cookie*)_cookie;
	free(device);
}


//	#pragma mark - driver module API


static float
intelgpio_support(device_node* parent)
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

	// check whether it's a intel platform gpio device
	const char* name;
	if (sDeviceManager->get_attr_string(parent, ACPI_DEVICE_CID_ITEM, &name,
		false) != B_OK) {
		return 0.0;
	}

	size_t device = 0;

	while (intelgpio_hids[device] != NULL) {
		if (strcmp(name, intelgpio_hids[device]) == 0) {
			TRACE("Intel Platform I2C device found! name %s\n", name);
			return 0.6f;
		}
		device++;
	}

	return 0.0;
}


static status_t
intelgpio_register_device(device_node* node)
{
	device_attr attrs[] = {
		{ B_DEVICE_PRETTY_NAME, B_STRING_TYPE, { .string = INTELGPIO_DEVICE_PRETTY_NAME }},
		{ NULL }
	};

	return sDeviceManager->register_node(node, INTELGPIO_DRIVER_NAME, attrs,
		NULL, NULL);
}


static status_t
intelgpio_init_driver(device_node* node, void** driverCookie)
{
	intelgpio_driver_cookie* device =
		(intelgpio_driver_cookie*)calloc(1, sizeof(intelgpio_driver_cookie));
	if (device == NULL)
		return B_NO_MEMORY;

	*driverCookie = device;

	device->node = node;

	const char* hid;
	device_node* parent = sDeviceManager->get_parent_node(node);
	sDeviceManager->get_attr_string(parent, ACPI_DEVICE_HID_ITEM, &hid, false);
	sDeviceManager->get_driver(parent, (driver_module_info**)&device->acpi,
		(void**)&device->acpi_cookie);

#ifdef TRACE_INTELGPIO
	const char* device_path;
	if (sDeviceManager->get_attr_string(parent, ACPI_DEVICE_PATH_ITEM,
		&device_path, false) == B_OK) {
		TRACE("intelgpio_init_driver %s\n", device_path);
	}
#endif
	sDeviceManager->put_node(parent);

	// find resources
	status_t status = device->acpi->walk_resources(device->acpi_cookie, (ACPI_STRING)"_CRS",
		intelgpio_scan_parse_callback, &device->crs);
	if (status != B_OK) {
		ERROR("Error while getting configuring device\n");
		free(device);
		return status;
	}
	if (device->crs.naddr == 0 || device->crs.irq == 0) {
		TRACE("skipping non configured device\n");
		free(device);
		return B_BAD_VALUE;
	}

	acpi_data buffer = {ACPI_ALLOCATE_BUFFER, NULL};
	status = device->acpi->evaluate_method(device->acpi_cookie, "_DSD", NULL, &buffer);
	if (status != B_OK) {
		ERROR("Method call _DSD failed\n");
		return status;
	}

	device->sc_device.npins = 0;

	acpi_object_type* object = (acpi_object_type*)buffer.pointer;
	if (object->object_type != ACPI_TYPE_PACKAGE || (object->package.count % 2) != 0) {
		ERROR("Invalid _DSD package\n");
		return status;
	}
	acpi_object_type *pointer = object->package.objects;
	for (uint32 i = 0; i < object->package.count; i += 2) {
		acpi_object_type* guid = &pointer[i];
		acpi_object_type* pkg = &pointer[i + 1];
		if (guid->object_type != ACPI_TYPE_BUFFER || guid->buffer.length != 16
			|| pkg->object_type != ACPI_TYPE_PACKAGE) {
			break;
		}
		if (hierarchicalGuid == *(guid_t*)guid->buffer.buffer) {
			uint32 group = 0;
			for (uint32 j = 0; j < pkg->package.count; j++) {
				acpi_object_type* property = &pkg->package.objects[j];
				if (property->object_type != ACPI_TYPE_PACKAGE || property->package.count != 2)
					continue;
				acpi_object_type* string = &property->package.objects[0];
				acpi_object_type* path = &property->package.objects[1];
				if (string->object_type != ACPI_TYPE_STRING
					|| path->object_type != ACPI_TYPE_STRING) {
					continue;
				}
				if (intelgpio_find_group_from_acpi(device, group, path->string.string) != B_OK)
					continue;
				device->sc_device.npins += device->sc_device.groups[group].size;
				group++;
				if (group >= 6)
					break;
			}
			device->sc_device.ngroups = group;
			continue;
		}

		if (propertyGuid != *(guid_t*)guid->buffer.buffer)
			continue;
		for (uint32 j = 0; j < pkg->package.count; j++) {
			acpi_object_type* property = &pkg->package.objects[j];
			if (property->object_type != ACPI_TYPE_PACKAGE || property->package.count != 2)
				continue;
			acpi_object_type* string = &property->package.objects[0];
			acpi_object_type* value = &property->package.objects[1];
			if (string->object_type != ACPI_TYPE_STRING || value->object_type != ACPI_TYPE_INTEGER)
				continue;
			if (strcmp("intc-gpio-pad-ownership-offset", string->string.string) == 0) {
				device->sc_device.padown_offset = value->integer.integer;
			} else if (strcmp("intc-gpio-pad-configuration-lock-offset", string->string.string)
				== 0) {
				device->sc_device.padcfglock_offset = value->integer.integer;
			} else if (strcmp("intc-gpio-host-software-pad-ownership-offset",
				string->string.string) == 0) {
				device->sc_device.hostown_offset = value->integer.integer;
			} else if (strcmp("intc-gpio-gpi-interrupt-status-offset", string->string.string)
				== 0) {
				device->sc_device.gpi_is = value->integer.integer;
			} else if (strcmp("intc-gpio-gpi-interrupt-enable-offset", string->string.string)
				== 0) {
				device->sc_device.gpi_ie = value->integer.integer;
			}
		}
		device->sc_device.pad_size = 16;
	}
	free(object);


	for (uint32 i = 0; i < device->crs.naddr; i++) {
		device->registersArea[i] = map_physical_memory("INTELGPIO memory mapped registers",
			device->crs.addr_bas[i], device->crs.addr_len[i], B_ANY_KERNEL_ADDRESS,
			B_KERNEL_READ_AREA | B_KERNEL_WRITE_AREA,
			(void**)&device->registers[i]);
		if (device->registersArea[i] < B_OK) {
			status = device->registersArea[i];
			goto err;
		}
		device->padbar[i] = read32(device->registers[i] + INTELGPIO_PADBAR);
	}

	{
		uint16 bar = 0xffff;
		for (int32 i = 0; i < device->sc_device.ngroups; i++) {
			if (device->sc_device.groups[i].bar != bar) {
				bar = device->sc_device.groups[i].bar;
				device->padbase[bar] = device->sc_device.groups[i].base;
			}
		}
	}

	device->padsize = device->sc_device.pad_size;
	device->npins = device->sc_device.npins;
	device->pin_cfg = (intelgpio_pincfg*)calloc(device->npins, sizeof(*device->pin_cfg));
	device->pin_ih = (intelgpio_intrhand*)calloc(device->npins, sizeof(*device->pin_ih));
	if (device->pin_cfg == NULL || device->pin_ih == NULL) {
		status = B_NO_MEMORY;
		goto err;
	}

	arch_int_configure_io_interrupt(device->crs.irq, device->crs.irq_triggering,
			device->crs.irq_polarity);

	// install interrupt handler
	status = install_io_interrupt_handler(device->crs.irq, (interrupt_handler)intelgpio_intr,
		device, 0);
	if (status != B_OK) {
		ERROR("install interrupt handler failed\n");
		goto err;
	}

	device->irq = device->crs.irq;

	return status;

err:
	free(device->pin_ih);
	free(device->pin_cfg);
	for (uint32 i = 0; i < device->crs.naddr; i++) {
		delete_area(device->registersArea[i]);
		device->registersArea[i] = -1;
	}
	return status;
}


static void
intelgpio_uninit_driver(void* driverCookie)
{
	TRACE("intelgpio_uninit_driver\n");
	intelgpio_driver_cookie* device = (intelgpio_driver_cookie*)driverCookie;

	remove_io_interrupt_handler(device->irq, (interrupt_handler)intelgpio_intr, device);

	free(device);
}


static status_t
intelgpio_register_child_devices(void* cookie)
{
	intelgpio_driver_cookie* device = (intelgpio_driver_cookie*)cookie;

	device_attr attrs[] = {
		{ B_DEVICE_PRETTY_NAME, B_STRING_TYPE, { .string = INTELGPIO_DEVICE_PRETTY_NAME }},
		{ NULL }
	};

	return sDeviceManager->register_node(device->node, INTELGPIO_DEVICE_NAME, attrs, NULL, NULL);
}


module_dependency module_dependencies[] = {
	{ B_DEVICE_MANAGER_MODULE_NAME, (module_info**)&sDeviceManager },
	{}
};


driver_module_info intelgpio_driver_module = {
	{
		INTELGPIO_DRIVER_NAME,
		0,
		NULL
	},

	intelgpio_support,
	intelgpio_register_device,
	intelgpio_init_driver,
	intelgpio_uninit_driver,
	intelgpio_register_child_devices,
	NULL,	// rescan
	NULL,	// removed
};


gpio_device_interface intelgpio_device_module = {
	{
		{
			INTELGPIO_DEVICE_NAME,
			0,
			NULL
		},
		NULL,	// supported devices
		NULL,	// register node
		intelgpio_init_device,
		intelgpio_uninit_device,
		NULL,	// register child devices
		NULL,	// rescan
		NULL,
	},

	intelgpio_read_pin,
	intelgpio_write_pin,
	intelgpio_intr_establish,
	intelgpio_intr_enable,
	intelgpio_intr_disable
};

module_info* modules[] = {
	(module_info*)&intelgpio_driver_module,
	(module_info*)&intelgpio_device_module,
	NULL
};
