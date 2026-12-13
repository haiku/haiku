/*
 * Copyright 2026, Haiku, Inc. All Rights Reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef _GPIO_H_
#define _GPIO_H_


#include <device_manager.h>
#include <KernelExport.h>


// device cookie
typedef void* gpio_device;


#define LR_GPIO_POLARITY	(3L << 1)
#define  LR_GPIO_ACTHI		(0L << 1)	// edge rising, level high
#define  LR_GPIO_ACTLO		(1L << 1)	// edge falling, level low
#define  LR_GPIO_ACTBOTH	(2L << 1)
#define LR_GPIO_MODE		(1L << 0)
#define  LR_GPIO_LEVEL		(0L << 0)
#define  LR_GPIO_EDGE		(1L << 0)


// device interface for GPIO
typedef struct {
	driver_module_info info;

	int		(*read_pin)(void *, int);
	void	(*write_pin)(void *, int, int);
	void	(*intr_establish)(void *, int, int, int, int (*)(void *), void *);
	void	(*intr_enable)(void *, int);
	void	(*intr_disable)(void *, int);
} gpio_device_interface;


#endif	/* _GPIO_H_ */
