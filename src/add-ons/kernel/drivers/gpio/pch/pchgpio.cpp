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

#define PCHGPIO_MAXCOM		5

#define PCHGPIO_CONF_TXSTATE		0x00000001
#define PCHGPIO_CONF_RXSTATE		0x00000002
#define PCHGPIO_CONF_RXINV		0x00800000
#define PCHGPIO_CONF_RXEV_EDGE		0x02000000
#define PCHGPIO_CONF_RXEV_ZERO		0x04000000
#define PCHGPIO_CONF_RXEV_MASK		0x06000000
#define PCHGPIO_CONF_PADRSTCFG_MASK	0xc0000000

#define PCHGPIO_PADBAR		0x00c


struct pchgpio_crs {
	uint32	irq;
	interrupt_trigger_mode	irq_triggering;
	interrupt_trigger_polarity	irq_polarity;
	uint8	irq_shareable;

	uint32	addr_bas[PCHGPIO_MAXCOM];
	uint32	addr_len[PCHGPIO_MAXCOM];
	uint32	naddr;
};

struct pchgpio_pincfg {
	uint32_t	pad_cfg_dw0;
	uint32_t	pad_cfg_dw1;
	int		gpi_ie;
};

struct pchgpio_intrhand {
	int (*ih_func)(void*);
	void* ih_arg;
};


struct pchgpio_device;

struct pchgpio_driver_cookie {
	device_node*				node;
	acpi_device_module_info*	acpi;
	acpi_device					acpi_cookie;

	struct pchgpio_crs			crs;
	const struct pchgpio_device* sc_device;

	area_id registersArea[PCHGPIO_MAXCOM];
	addr_t registers[PCHGPIO_MAXCOM];

	uint16		padbar[PCHGPIO_MAXCOM];
	uint16		padbase[PCHGPIO_MAXCOM];

	int					 		padsize;
	int 						npins;
	struct pchgpio_pincfg*		pin_cfg;
	struct pchgpio_intrhand*	pin_ih;
	uint32						irq;
};


struct pchgpio_device_cookie {
	pchgpio_driver_cookie*		driver_cookie;
	int32						stop_watching;
};


#define PCHGPIO_DRIVER_NAME "drivers/gpio/pch_gpio/driver_v1"
#define PCHGPIO_DEVICE_NAME "drivers/gpio/pch_gpio/device_v1"
#define PCHGPIO_DEVICE_PRETTY_NAME "PCH GPIO Device"

#define nitems(x)	B_COUNT_OF(x)
#define write32(address, data) (*((volatile uint32*)(address)) = (data))
#define read32(address) (*((volatile uint32*)(address)))
#define KASSERT(x)


struct pchgpio_group {
	uint8_t		bar;
	uint8_t		bank;
	uint16_t	base;
	uint16_t	limit;
	int16_t		gpiobase;
};

struct pchgpio_device {
	uint16_t	pad_size;
	uint16_t	gpi_is;
	uint16_t	gpi_ie;
	const struct pchgpio_group* groups;
	int		ngroups;
	int		npins;
};

struct pchgpio_match {
	const char	*hid;
	const struct pchgpio_device* device;
};


const char* pchgpio_hids[] = {
	"INT344B",
	"INT3450",
	"INT3451",
	"INT345D",
	"INT34BB",
	"INT34C5",
	"INT34C6",
	"INT34C8",
	"INTC1055",
	"INTC1056",
	"INTC1057",
	"INTC105E",
	"INTC1082",
	"INTC1083",
	"INTC1085",
	NULL
};


/* Sunrisepoint-LP */

const struct pchgpio_group spt_lp_groups[] =
{
	/* Community 0 */
	{ 0, 0, 0, 23, 0 },		/* GPP_A */
	{ 0, 1, 24, 47, 24 },		/* GPP_B */

	/* Community 1 */
	{ 1, 0, 48, 71, 48 },		/* GPP_C */
	{ 1, 1, 72, 95, 72 },		/* GPP_D */
	{ 1, 2, 96, 119, 96 },		/* GPP_E */

	/* Community 3 */
	{ 2, 0, 120, 143, 120 },	/* GPP_F */
	{ 2, 1, 144, 151, 144 },	/* GPP_G */
};

const struct pchgpio_device spt_lp_device =
{
	.pad_size = 8,
	.gpi_is = 0x100,
	.gpi_ie = 0x120,
	.groups = spt_lp_groups,
	.ngroups = nitems(spt_lp_groups),
	.npins = 176,
};

/* Sunrisepoint-H */

const struct pchgpio_group spt_h_groups[] =
{
	/* Community 0 */
	{ 0, 0, 0, 23, 0 },		/* GPP_A */
	{ 0, 1, 24, 47, 24 },		/* GPP_B */

	/* Community 1 */
	{ 1, 0, 48, 71, 48 },		/* GPP_C */
	{ 1, 1, 72, 95, 72 },		/* GPP_D */
	{ 1, 2, 96, 108, 96 },		/* GPP_E */
	{ 1, 3, 109, 132, 120 },	/* GPP_F */
	{ 1, 4, 133, 156, 144 },	/* GPP_G */
	{ 1, 5, 157, 180, 168 },	/* GPP_H */

	/* Community 3 */
	{ 2, 0, 181, 191, 192 },	/* GPP_I */
};

const struct pchgpio_device spt_h_device =
{
	.pad_size = 8,
	.gpi_is = 0x100,
	.gpi_ie = 0x120,
	.groups = spt_h_groups,
	.ngroups = nitems(spt_h_groups),
	.npins = 224,
};

/* Cannon Lake-H */

const struct pchgpio_group cnl_h_groups[] =
{
	/* Community 0 */
	{ 0, 0, 0, 24, 0 },		/* GPP_A */
	{ 0, 1, 25, 50, 32 },		/* GPP_B */

	/* Community 1 */
	{ 1, 0, 51, 74, 64 },		/* GPP_C */
	{ 1, 1, 75, 98, 96 },		/* GPP_D */
	{ 1, 2, 99, 106, 128 },		/* GPP_G */

	/* Community 3 */
	{ 2, 0, 155, 178, 192 },	/* GPP_K */
	{ 2, 1, 179, 202, 224 },	/* GPP_H */
	{ 2, 2, 203, 215, 256 },	/* GPP_E */
	{ 2, 3, 216, 239, 288 },	/* GPP_F */

	/* Community 4 */
	{ 3, 2, 269, 286, 320 },	/* GPP_I */
	{ 3, 3, 287, 298, 352 },	/* GPP_J */
};

const struct pchgpio_device cnl_h_device =
{
	.pad_size = 16,
	.gpi_is = 0x100,
	.gpi_ie = 0x120,
	.groups = cnl_h_groups,
	.ngroups = nitems(cnl_h_groups),
	.npins = 384,
};

/* Cannon Lake-LP */

const struct pchgpio_group cnl_lp_groups[] =
{
	/* Community 0 */
	{ 0, 0, 0, 24, 0 },		/* GPP_A */
	{ 0, 1, 25, 50, 32 },		/* GPP_B */
	{ 0, 2, 51, 58, 64 },		/* GPP_G */

	/* Community 1 */
	{ 1, 0, 68, 92, 96 },		/* GPP_D */
	{ 1, 1, 93, 116, 128 },		/* GPP_F */
	{ 1, 2, 117, 140, 160 },	/* GPP_H */

	/* Community 4 */
	{ 2, 0, 181, 204, 256 },	/* GPP_C */
	{ 2, 1, 205, 228, 288 },	/* GPP_E */
};

const struct pchgpio_device cnl_lp_device =
{
	.pad_size = 16,
	.gpi_is = 0x100,
	.gpi_ie = 0x120,
	.groups = cnl_lp_groups,
	.ngroups = nitems(cnl_lp_groups),
	.npins = 320,
};

/* Tiger Lake-LP */

const struct pchgpio_group tgl_lp_groups[] =
{
	/* Community 0 */
	{ 0, 0, 0, 25, 0 },		/* GPP_B */
	{ 0, 1, 26, 41, 32 },		/* GPP_T */
	{ 0, 2, 42, 66, 64 },		/* GPP_A */

	/* Community 1 */
	{ 1, 0, 67, 74, 96 },		/* GPP_S */
	{ 1, 1, 75, 98, 128 },		/* GPP_H */
	{ 1, 2, 99, 119, 160 },		/* GPP_D */
	{ 1, 3, 120, 143, 192 },	/* GPP_U */

	/* Community 4 */
	{ 2, 0, 171, 194, 256 },	/* GPP_C */
	{ 2, 1, 195, 219, 288 },	/* GPP_F */
	{ 2, 3, 226, 250, 320 },	/* GPP_E */

	/* Community 5 */
	{ 3, 0, 260, 267, 352 },	/* GPP_R */
};

const struct pchgpio_device tgl_lp_device =
{
	.pad_size = 16,
	.gpi_is = 0x100,
	.gpi_ie = 0x120,
	.groups = tgl_lp_groups,
	.ngroups = nitems(tgl_lp_groups),
	.npins = 360,
};

/* Tiger Lake-H */

const struct pchgpio_group tgl_h_groups[] =
{
	/* Community 0 */
	{ 0, 0, 0, 24, 0 },		/* GPP_A */
	{ 0, 1, 25, 44, 32 },		/* GPP_R */
	{ 0, 2, 45, 70, 64 },		/* GPP_B */

	/* Community 1 */
	{ 1, 0, 79, 104, 128 },		/* GPP_D */
	{ 1, 1, 105, 128, 160 },	/* GPP_C */
	{ 1, 2, 129, 136, 192 },	/* GPP_S */
	{ 1, 3, 137, 153, 224 },	/* GPP_G */

	/* Community 3 */
	{ 2, 0, 181, 193, 288 },	/* GPP_E */
	{ 2, 1, 194, 217, 320 },	/* GPP_F */

	/* Community 4 */
	{ 2, 0, 218, 241, 352 },	/* GPP_H */
	{ 2, 1, 242, 251, 384 },	/* GPP_J */
	{ 2, 2, 252, 266, 416 },	/* GPP_K */

	/* Community 5 */
	{ 3, 0, 267, 281, 448 },	/* GPP_I */
};

const struct pchgpio_device tgl_h_device =
{
	.pad_size = 16,
	.gpi_is = 0x100,
	.gpi_ie = 0x120,
	.groups = tgl_h_groups,
	.ngroups = nitems(tgl_h_groups),
	.npins = 480,
};

/* Alder Lake-S */

const struct pchgpio_group adl_s_groups[] =
{
	/* Community 0 */
	{ 0, 0, 0, 24, 0 },		/* GPP_I */
	{ 0, 1, 25, 47, 32 },		/* GPP_R */
	{ 0, 2, 48, 59, 64 },		/* GPP_J */

	/* Community 1 */
	{ 1, 0, 95, 118, 160 },		/* GPP_B */
	{ 1, 1, 119, 126, 192 },	/* GPP_G */
	{ 1, 2, 127, 150, 224 },	/* GPP_H */

	/* Community 3 */
	{ 2, 1, 160, 175, 256 },	/* GPP_A */
	{ 2, 2, 176, 199, 288 },	/* GPP_C */

	/* Community 4 */
	{ 3, 0, 200, 207, 320 },	/* GPP_S */
	{ 3, 1, 208, 230, 352 },	/* GPP_E */
	{ 3, 2, 231, 245, 384 },	/* GPP_K */
	{ 3, 3, 246, 269, 416 },	/* GPP_F */

	/* Community 5 */
	{ 4, 0, 270, 294, 448 },	/* GPP_D */
};

const struct pchgpio_device adl_s_device =
{
	.pad_size = 16,
	.gpi_is = 0x200,
	.gpi_ie = 0x220,
	.groups = adl_s_groups,
	.ngroups = nitems(adl_s_groups),
	.npins = 480,
};

/* Alder Lake-N */

const struct pchgpio_group adl_n_groups[] =
{
	/* Community 0 */
	{ 0, 0, 0, 25, 0 },		/* GPP_B */
	{ 0, 1, 26, 41, 32 },		/* GPP_T */
	{ 0, 2, 42, 66, 64 },		/* GPP_A */

	/* Community 1 */
	{ 1, 0, 67, 74, 96 },		/* GPP_S */
	{ 1, 1, 75, 94, 128 },		/* GPP_I */
	{ 1, 2, 95, 118, 160 },		/* GPP_H */
	{ 1, 3, 119, 139, 192 },	/* GPP_D */

	/* Community 4 */
	{ 2, 0, 169, 192, 256 },	/* GPP_C */
	{ 2, 1, 193, 217, 288 },	/* GPP_F */
	{ 2, 3, 224, 248, 320 },	/* GPP_E */

	/* Community 5 */
	{ 3, 0, 249, 256, 352 },	/* GPP_R */
};

const struct pchgpio_device adl_n_device =
{
	.pad_size = 16,
	.gpi_is = 0x100,
	.gpi_ie = 0x120,
	.groups = adl_n_groups,
	.ngroups = nitems(adl_n_groups),
	.npins = 384,
};

/* Meteor Lake-P */

const struct pchgpio_group mtl_p_groups[] =
{
	/* Community 0 */
	{ 0, 1, 5, 28, 32 },		/* GPP_V */
	{ 0, 2, 29, 52, 64 },		/* GPP_C */

	/* Community 1 */
	{ 1, 0, 53, 77, 96 },		/* GPP_A */
	{ 1, 1, 78, 102, 128 },		/* GPP_E */

	/* Community 3 */
	{ 2, 0, 103, 128, 160 },	/* GPP_H */
	{ 2, 1, 129, 154, 192 },	/* GPP_F */

	/* Community 4 */
	{ 3, 0, 184, 191, 288 },	/* GPP_S */

	/* Community 5 */
	{ 4, 0, 204, 228, 352 },	/* GPP_B */
	{ 4, 1, 229, 253, 384 },	/* GPP_D */
};

const struct pchgpio_device mtl_p_device =
{
	.pad_size = 16,
	.gpi_is = 0x200,
	.gpi_ie = 0x210,
	.groups = mtl_p_groups,
	.ngroups = nitems(mtl_p_groups),
	.npins = 416,
};

/* Meteor Lake-S */

const struct pchgpio_group mtl_s_groups[] =
{
	/* Community 0 */
	{ 0, 0, 0, 27, 0 },		/* GPP_A */
	{ 0, 2, 47, 73, 64 },		/* GPP_C */

	/* Community 1 */
	{ 1, 0, 74, 93, 96 },		/* GPP_B */
	{ 1, 2, 96, 119, 160 },		/* GPP_D */
};

const struct pchgpio_device mtl_s_device =
{
	.pad_size = 16,
	.gpi_is = 0x200,
	.gpi_ie = 0x210,
	.groups = mtl_s_groups,
	.ngroups = nitems(mtl_s_groups),
	.npins = 192,
};

/* Jasper Lake */

const struct pchgpio_group jsl_groups[] =
{
	/* Community 0 */
	{ 0, 0, 0, 19, 320 },		/* GPP_F */
	{ 0, 2, 29, 54, 32 },		/* GPP_B */
	{ 0, 3, 55, 75, 64 },		/* GPP_A */
	{ 0, 4, 76, 83, 96 },		/* GPP_S */
	{ 0, 5, 84, 91, 128 },		/* GPP_R */

	/* Community 1 */
	{ 1, 0, 92, 115, 160 },		/* GPP_H */
	{ 1, 1, 116, 141, 192 },	/* GPP_D */
	{ 1, 3, 171, 194, 256 },	/* GPP_C */

	/* Community 4 */
	{ 2, 1, 201, 224, 288 },	/* GPP_E */

	/* Community 5 */
	{ 3, 3, 225, 232, 0 },		/* GPP_G */

};

const struct pchgpio_device jsl_device =
{
	.pad_size = 8,
	.gpi_is = 0x100,
	.gpi_ie = 0x120,
	.groups = jsl_groups,
	.ngroups = nitems(jsl_groups),
	.npins = 233,
};


struct pchgpio_match pchgpio_devices[] = {
	{ "INT344B", &spt_lp_device },
	{ "INT3450", &cnl_h_device },
	{ "INT3451", &spt_h_device },
	{ "INT345D", &spt_h_device },
	{ "INT34BB", &cnl_lp_device },
	{ "INT34C5", &tgl_lp_device },
	{ "INT34C6", &tgl_h_device },
	{ "INTC1055", &tgl_lp_device },
	{ "INTC1056", &adl_s_device },
	{ "INTC1057", &adl_n_device },
	{ "INTC1085", &adl_s_device },
	{ "INTC1082", &mtl_s_device },
	{ "INTC1083", &mtl_p_device },
	{ "INTC105E", &mtl_p_device },
	{ "INT34C8", &jsl_device },
};


#define TRACE_PCHGPIO
#ifdef TRACE_PCHGPIO
#	define TRACE(x...) dprintf("pchgpio: " x)
#else
#	define TRACE(x...)
#endif
#define ERROR(x...) dprintf("pchgpio: " x)


static device_manager_info* sDeviceManager;


static acpi_status
pchgpio_scan_parse_callback(ACPI_RESOURCE* res, void* context)
{
	struct pchgpio_crs* crs = (struct pchgpio_crs*)context;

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
	}

	return B_OK;
}


// pragma mark: - gpio API

static const struct pchgpio_group*
pchgpio_find_group(struct pchgpio_driver_cookie* sc, int pin)
{
	int i, npads;

	for (i = 0; i < sc->sc_device->ngroups; i++) {
		npads = 1 + sc->sc_device->groups[i].limit -
		    sc->sc_device->groups[i].base;

		if (pin >= sc->sc_device->groups[i].gpiobase &&
		    pin < sc->sc_device->groups[i].gpiobase + npads)
			return &sc->sc_device->groups[i];
	}
	return NULL;
}


int
pchgpio_read_pin(void* cookie, int pin)
{
	pchgpio_device_cookie* device = (pchgpio_device_cookie*)cookie;
	pchgpio_driver_cookie* sc = device->driver_cookie;
	const struct pchgpio_group* group;
	uint32_t reg;
	uint16_t pad;
	uint8_t bar;

	group = pchgpio_find_group(sc, pin);
	bar = group->bar;
	pad = group->base + (pin - group->gpiobase) - sc->padbase[bar];

	reg = read32(sc->registers[bar] + sc->padbar[bar] + pad * sc->padsize);

	return !!(reg & PCHGPIO_CONF_RXSTATE);
}


void
pchgpio_write_pin(void* cookie, int pin, int value)
{
	pchgpio_device_cookie* device = (pchgpio_device_cookie*)cookie;
	pchgpio_driver_cookie* sc = device->driver_cookie;
	const struct pchgpio_group* group;
	uint32_t reg;
	uint16_t pad;
	uint8_t bar;

	group = pchgpio_find_group(sc, pin);
	bar = group->bar;
	pad = group->base + (pin - group->gpiobase) - sc->padbase[bar];

	reg = read32(sc->registers[bar] + sc->padbar[bar] + pad * sc->padsize);
	if (value)
		reg |= PCHGPIO_CONF_TXSTATE;
	else
		reg &= ~PCHGPIO_CONF_TXSTATE;
	write32(sc->registers[bar] + sc->padbar[bar] + pad * sc->padsize, reg);
}


void
pchgpio_intr_establish(void* cookie, int pin, int flags, int level,
    int (*func)(void*), void* arg)
{
	TRACE("pchgpio_intr_establish %d\n", pin);
	pchgpio_device_cookie* device = (pchgpio_device_cookie*)cookie;
	pchgpio_driver_cookie* sc = device->driver_cookie;
	const struct pchgpio_group* group;
	uint32_t reg;
	uint16_t pad;
	uint8_t bank, bar;

	KASSERT(pin >= 0);

	group = pchgpio_find_group(sc, pin);
	if (group == NULL)
		return;

	bar = group->bar;
	bank = group->bank;
	pad = group->base + (pin - group->gpiobase) - sc->padbase[bar];

	sc->pin_ih[pin].ih_func = func;
	sc->pin_ih[pin].ih_arg = arg;

	reg = read32(sc->registers[bar] + sc->padbar[bar] + pad * sc->padsize);
	reg &= ~(PCHGPIO_CONF_RXEV_MASK | PCHGPIO_CONF_RXINV);
	if ((flags & LR_GPIO_MODE) == 1)
		reg |= PCHGPIO_CONF_RXEV_EDGE;
	if ((flags & LR_GPIO_POLARITY) == LR_GPIO_ACTLO)
		reg |= PCHGPIO_CONF_RXINV;
	if ((flags & LR_GPIO_POLARITY) == LR_GPIO_ACTBOTH)
		reg |= PCHGPIO_CONF_RXEV_EDGE | PCHGPIO_CONF_RXEV_ZERO;
	write32(sc->registers[bar] + sc->padbar[bar] + pad * sc->padsize, reg);

	reg = read32(sc->registers[bar] + sc->sc_device->gpi_ie + bank * 4);
	reg |= (1 << (pin - group->gpiobase));
	write32(sc->registers[bar] + sc->sc_device->gpi_ie + bank * 4, reg);
}


void
pchgpio_intr_enable(void* cookie, int pin)
{
	pchgpio_device_cookie* device = (pchgpio_device_cookie*)cookie;
	pchgpio_driver_cookie* sc = device->driver_cookie;
	const struct pchgpio_group* group;
	uint32_t reg;
	//uint16_t pad;
	uint8_t bank, bar;

	KASSERT(pin >= 0);

	group = pchgpio_find_group(sc, pin);
	if (group == NULL)
		return;

	bar = group->bar;
	bank = group->bank;
	//pad = group->base + (pin - group->gpiobase) - sc->padbase[bar];

	reg = read32(sc->registers[bar] + sc->sc_device->gpi_ie + bank * 4);
	reg |= (1 << (pin - group->gpiobase));
	write32(sc->registers[bar] + sc->sc_device->gpi_ie + bank * 4, reg);
}


void
pchgpio_intr_disable(void* cookie, int pin)
{
	pchgpio_device_cookie* device = (pchgpio_device_cookie*)cookie;
	pchgpio_driver_cookie* sc = device->driver_cookie;
	const struct pchgpio_group* group;
	uint32_t reg;
	//uint16_t pad;
	uint8_t bank, bar;

	KASSERT(pin >= 0);

	group = pchgpio_find_group(sc, pin);
	if (group == NULL)
		return;

	bar = group->bar;
	bank = group->bank;
	//pad = group->base + (pin - group->gpiobase) - sc->padbase[bar];

	reg = read32(sc->registers[bar] + sc->sc_device->gpi_ie + bank * 4);
	reg &= ~(1 << (pin - group->gpiobase));
	write32(sc->registers[bar] + sc->sc_device->gpi_ie + bank * 4, reg);
}


int
pchgpio_intr_handle(pchgpio_driver_cookie* sc, int group, int bit)
{
	uint32_t enable;
	int gpiobase, pin, handled = 0;
	uint8_t bank, bar;

	bar = sc->sc_device->groups[group].bar;
	bank = sc->sc_device->groups[group].bank;
	gpiobase = sc->sc_device->groups[group].gpiobase;

	pin = gpiobase + bit;

	if (sc->pin_ih[pin].ih_func) {
		cpu_status state = disable_interrupts();
		sc->pin_ih[pin].ih_func(sc->pin_ih[pin].ih_arg);
		restore_interrupts(state);
		handled = 1;
	} else {
		/* Mask unhandled interrupt */
		enable = read32(sc->registers[bar] + sc->sc_device->gpi_ie + bank * 4);
		enable &= ~(1 << bit);
		write32(sc->registers[bar] + sc->sc_device->gpi_ie + bank * 4, enable);
	}

	return handled;
}


static int32
pchgpio_intr(void* arg)
{
	pchgpio_driver_cookie* sc = (pchgpio_driver_cookie*)arg;
	uint32_t status, enable;
	int group, bit, handled = 0;
	uint16_t base, limit;
	uint8_t bank, bar;

	for (group = 0; group < sc->sc_device->ngroups; group++) {
		bar = sc->sc_device->groups[group].bar;
		bank = sc->sc_device->groups[group].bank;
		base = sc->sc_device->groups[group].base;
		limit = sc->sc_device->groups[group].limit;

		status = read32(sc->registers[bar] + sc->sc_device->gpi_is + bank * 4);
		write32(sc->registers[bar] + sc->sc_device->gpi_is + bank * 4, status);
		enable = read32(sc->registers[bar] + sc->sc_device->gpi_ie + bank * 4);
		status &= enable;
		if (status == 0)
			continue;

		for (bit = 0; bit <= (limit - base); bit++) {
			if (status & (1 << bit))
				handled |= pchgpio_intr_handle(sc, group, bit);
		}
	}

	return handled;
}


//	#pragma mark - device module API


static status_t
pchgpio_init_device(device_node* node, void** cookie)
{
	pchgpio_driver_cookie* driver;
	{
		device_node* parent = sDeviceManager->get_parent_node(node);
		sDeviceManager->get_driver(parent, NULL, (void**)&driver);
		sDeviceManager->put_node(parent);
	}

	pchgpio_device_cookie* device = new pchgpio_device_cookie;
	device->driver_cookie = driver;
	*cookie = device;
	return B_OK;
}


static void
pchgpio_uninit_device(void* _cookie)
{
	pchgpio_device_cookie* device = (pchgpio_device_cookie*)_cookie;
	free(device);
}


//	#pragma mark - driver module API


static float
pchgpio_support(device_node* parent)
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

	while (pchgpio_hids[device] != NULL) {
		if (strcmp(name, pchgpio_hids[device]) == 0) {
			TRACE("PCH I2C device found! name %s\n", name);
			return 0.6f;
		}
		device++;
	}

	return 0.0;
}


static status_t
pchgpio_register_device(device_node* node)
{
	device_attr attrs[] = {
		{ B_DEVICE_PRETTY_NAME, B_STRING_TYPE, { .string = "PCH GPIO" }},
		{ NULL }
	};

	return sDeviceManager->register_node(node, PCHGPIO_DRIVER_NAME, attrs,
		NULL, NULL);
}


static status_t
pchgpio_init_driver(device_node* node, void** driverCookie)
{
	pchgpio_driver_cookie* device =
		(pchgpio_driver_cookie*)calloc(1, sizeof(pchgpio_driver_cookie));
	if (device == NULL)
		return B_NO_MEMORY;

	*driverCookie = device;

	device->node = node;

	const char* hid;
	device_node* parent = sDeviceManager->get_parent_node(node);
	sDeviceManager->get_attr_string(parent, ACPI_DEVICE_HID_ITEM, &hid, false);
	sDeviceManager->get_driver(parent, (driver_module_info**)&device->acpi,
		(void**)&device->acpi_cookie);

#ifdef TRACE_PCHGPIO
	const char* device_path;
	if (sDeviceManager->get_attr_string(parent, ACPI_DEVICE_PATH_ITEM,
		&device_path, false) == B_OK) {
		TRACE("pchgpio_init_driver %s\n", device_path);
	}
#endif
	sDeviceManager->put_node(parent);

	// find resources
	status_t status = device->acpi->walk_resources(device->acpi_cookie, (ACPI_STRING)"_CRS",
		pchgpio_scan_parse_callback, &device->crs);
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

	for (uint32 i = 0; i < device->crs.naddr; i++) {
		device->registersArea[i] = map_physical_memory("PCHGPIO memory mapped registers",
			device->crs.addr_bas[i], device->crs.addr_len[i], B_ANY_KERNEL_ADDRESS,
			B_KERNEL_READ_AREA | B_KERNEL_WRITE_AREA,
			(void**)&device->registers[i]);
		if (device->registersArea[i] < B_OK) {
			status = device->registersArea[i];
			goto err;
		}
		device->padbar[i] = read32(device->registers[i] + PCHGPIO_PADBAR);
	}

	TRACE("found a configured device, finding our model\n");

	for (uint32 i = 0; i < B_COUNT_OF(pchgpio_devices); i++) {
		if (strcmp(pchgpio_devices[i].hid, hid) == 0) {
			device->sc_device = pchgpio_devices[i].device;
			break;
		}
	}

	{
		uint16 bar = 0xffff;
		for (int32 i = 0; i < device->sc_device->ngroups; i++) {
			if (device->sc_device->groups[i].bar != bar) {
				bar = device->sc_device->groups[i].bar;
				device->padbase[bar] = device->sc_device->groups[i].base;
			}
		}
	}

	device->padsize = device->sc_device->pad_size;
	device->npins = device->sc_device->npins;
	device->pin_cfg = (pchgpio_pincfg*)calloc(device->npins, sizeof(*device->pin_cfg));
	device->pin_ih = (pchgpio_intrhand*)calloc(device->npins, sizeof(*device->pin_ih));
	if (device->pin_cfg == NULL || device->pin_ih == NULL) {
		status = B_NO_MEMORY;
		goto err;
	}

	arch_int_configure_io_interrupt(device->crs.irq, device->crs.irq_triggering,
			device->crs.irq_polarity);

	// install interrupt handler
	status = install_io_interrupt_handler(device->crs.irq, (interrupt_handler)pchgpio_intr,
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
pchgpio_uninit_driver(void* driverCookie)
{
	TRACE("pchgpio_uninit_driver\n");
	pchgpio_driver_cookie* device = (pchgpio_driver_cookie*)driverCookie;

	remove_io_interrupt_handler(device->irq, (interrupt_handler)pchgpio_intr, device);

	free(device);
}


static status_t
pchgpio_register_child_devices(void* cookie)
{
	pchgpio_driver_cookie* device = (pchgpio_driver_cookie*)cookie;

	device_attr attrs[] = {
		{ B_DEVICE_PRETTY_NAME, B_STRING_TYPE, { .string = PCHGPIO_DEVICE_PRETTY_NAME }},
		{ NULL }
	};

	return sDeviceManager->register_node(device->node, PCHGPIO_DEVICE_NAME, attrs, NULL, NULL);
}


module_dependency module_dependencies[] = {
	{ B_DEVICE_MANAGER_MODULE_NAME, (module_info**)&sDeviceManager },
	{}
};


driver_module_info pchgpio_driver_module = {
	{
		PCHGPIO_DRIVER_NAME,
		0,
		NULL
	},

	pchgpio_support,
	pchgpio_register_device,
	pchgpio_init_driver,
	pchgpio_uninit_driver,
	pchgpio_register_child_devices,
	NULL,	// rescan
	NULL,	// removed
};


gpio_device_interface pchgpio_device_module = {
	{
		{
			PCHGPIO_DEVICE_NAME,
			0,
			NULL
		},
		NULL,	// supported devices
		NULL,	// register node
		pchgpio_init_device,
		pchgpio_uninit_device,
		NULL,	// register child devices
		NULL,	// rescan
		NULL,
	},

	pchgpio_read_pin,
	pchgpio_write_pin,
	pchgpio_intr_establish,
	pchgpio_intr_enable,
	pchgpio_intr_disable
};

module_info* modules[] = {
	(module_info*)&pchgpio_driver_module,
	(module_info*)&pchgpio_device_module,
	NULL
};
