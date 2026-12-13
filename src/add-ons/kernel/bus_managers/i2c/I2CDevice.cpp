/*
 * Copyright 2020, Jérôme Duval, jerome.duval@gmail.com.
 * Distributed under the terms of the MIT License.
 */


#include "I2CPrivate.h"

extern "C" {
#	include "acpi.h"
}
#include <gpio.h>


I2CDevice::I2CDevice(device_node *node, I2CBus* bus, i2c_addr slaveAddress, acpi_handle handle)
	:
	fNode(node),
	fBus(bus),
	fSlaveAddress(slaveAddress),
	fInterrupt(0),
	fGpioHandle(NULL),
	fGpioPin(0),
	fEventSem(-1),
	fEventThread(-1),
	fHandler(NULL),
	fData(NULL)
{
	CALLED();

	// Find I2C resources with ACPI
	fCrs = {};
	status_t status = gACPI->walk_resources(handle, (ACPI_STRING)"_CRS",
		_ScanParseCallback, &fCrs);
	if (status != B_OK) {
		ERROR("Error while getting I2C resources\n");
		return;
	}
}


I2CDevice::~I2CDevice()
{
	if (fInterrupt > 0)
		remove_io_interrupt_handler(fInterrupt, _InterruptHandler, (void*)this);

	delete_sem(fEventSem);
	fEventSem = -1;
	int32 result = 0;
	wait_for_thread(fEventThread, &result);
	fEventThread = -1;
}


status_t
I2CDevice::InitCheck()
{
	return B_OK;
}


status_t
I2CDevice::ExecCommand(i2c_op op, const void *cmdBuffer,
	size_t cmdLength, void* dataBuffer, size_t dataLength)
{
	return fBus->ExecCommand(op, fSlaveAddress, cmdBuffer, cmdLength,
		dataBuffer, dataLength);
}


status_t
I2CDevice::AcquireBus()
{
	return fBus->AcquireBus();
}


void
I2CDevice::ReleaseBus()
{
	fBus->ReleaseBus();
}


status_t
I2CDevice::IntrEstablish(interrupt_handler handler, void* data)
{
	CALLED();
	status_t status = B_ERROR;
	fHandler = handler;
	fData = data;
	if (fInterrupt == 0 && fCrs.irq > 0) {
		interrupt_trigger_mode mode =
			fCrs.irq_triggering != ACPI_EDGE_SENSITIVE ? B_LEVEL_TRIGGERED : B_EDGE_TRIGGERED;
		interrupt_trigger_polarity polarity =
			fCrs.irq_polarity != ACPI_ACTIVE_LOW ? B_HIGH_ACTIVE_POLARITY : B_LOW_ACTIVE_POLARITY;

		arch_int_configure_io_interrupt(fCrs.irq, mode, polarity);
		status = install_io_interrupt_handler(fCrs.irq, _InterruptHandler, (void*)this, 0);
		if (status == B_OK)
			fInterrupt = fCrs.irq;
	} else if (fCrs.gpio_handle != 0) {
		char gpioPath[128];
		if (gACPI->get_name(fCrs.gpio_handle, 0, gpioPath, sizeof(gpioPath)) == B_OK) {
			TRACE_ALWAYS("I2CDevice::IntrEstablish() found path %s\n", gpioPath);
			device_node* deviceRoot = gDeviceManager->get_root_node();
			device_attr acpiAttrs[] = {
				{ B_DEVICE_BUS, B_STRING_TYPE, { .string = "acpi" }},
				{ ACPI_DEVICE_PATH_ITEM, B_STRING_TYPE, { .string = gpioPath }},
				{ NULL }
			};
			device_node *acpiNode = NULL;
			if (gDeviceManager->find_child_node(deviceRoot, acpiAttrs, &acpiNode) != B_OK) {
				ERROR("I2CDevice::IntrEstablish() failed to find node for path\n");
				return ENODEV;
			}
			dprintf("I2CDevice::IntrEstablish() found acpi gpio node\n");
			device_attr childAttrs[] = {
				{ NULL }
			};
			device_node *gpioDriverNode = NULL;
			if (gDeviceManager->find_child_node(acpiNode, childAttrs, &gpioDriverNode) != B_OK) {
				ERROR("I2CDevice::IntrEstablish() failed to find gpio driver node\n");
				return ENODEV;
			}
			dprintf("I2CDevice::IntrEstablish() found gpio driver node\n");
			device_node *gpioDeviceNode = NULL;
			if (gDeviceManager->find_child_node(gpioDriverNode, childAttrs, &gpioDeviceNode) != B_OK) {
				ERROR("I2CDevice::IntrEstablish() failed to find gpio device node\n");
				return ENODEV;
			}
			TRACE_ALWAYS("I2CDevice::IntrEstablish() found gpio device node\n");
			gpio_device_interface* gpio = NULL;
			void* gpioCookie;

			status = gDeviceManager->get_driver(gpioDeviceNode, (driver_module_info **)&gpio, (void **)&gpioCookie);
			if (status == B_OK) {
				interrupt_trigger_mode mode =
					fCrs.irq_triggering != ACPI_EDGE_SENSITIVE ? B_LEVEL_TRIGGERED : B_EDGE_TRIGGERED;
				interrupt_trigger_polarity polarity =
					fCrs.irq_polarity != ACPI_ACTIVE_LOW ? B_HIGH_ACTIVE_POLARITY : B_LOW_ACTIVE_POLARITY;
				TRACE("found mode %s polarity %s\n", (mode == B_LEVEL_TRIGGERED ? "level" : "edge"),
					(polarity == B_LOW_ACTIVE_POLARITY ? "active-low" : "active-high"));
				uint32 flags = (mode == B_LEVEL_TRIGGERED ? LR_GPIO_LEVEL : LR_GPIO_EDGE)
					| (polarity == B_LOW_ACTIVE_POLARITY ? LR_GPIO_ACTLO : LR_GPIO_ACTHI);
				gpio->intr_establish(gpioCookie, fCrs.gpio_pin, flags, 0, _InterruptHandler, (void*)this);
				TRACE_ALWAYS("I2CDevice::IntrEstablish() gpio intr_establish done\n");
			}
		}
	}

	if (status == B_OK) {
		fEventSem = create_sem(0, "I2C Device Event");
		fEventThread = spawn_kernel_thread(_EventThread, "i2c event thread", B_URGENT_PRIORITY,
			(void*)this);
		if (fEventThread >= 0)
			resume_thread(fEventThread);
	} else {
			fHandler = NULL;
			fData = NULL;
	}
	return status;
}


/*static*/ int32
I2CDevice::_InterruptHandler(void* data)
{
	release_sem_etc(((I2CDevice*)data)->fEventSem, 1, B_DO_NOT_RESCHEDULE);
	return B_HANDLED_INTERRUPT;
}


/*static*/ int32
I2CDevice::_EventThread(void* data)
{
	((I2CDevice*)data)->_CompleteEvents();
	return B_OK;
}


void
I2CDevice::_CompleteEvents()
{
	while (fEventSem != -1) {
		if (acquire_sem(fEventSem) < B_OK)
			continue;

		// eat up sems that have been released by multiple interrupts
		int32 semCount = 0;
		get_sem_count(fEventSem, &semCount);
		if (semCount > 0)
			acquire_sem_etc(fEventSem, semCount, B_RELATIVE_TIMEOUT, 0);

		(*fHandler)(fData);
	}
}


/*static*/ acpi_status
I2CDevice::_ScanParseCallback(ACPI_RESOURCE *res, void *context)
{
	struct i2c_crs* crs = (struct i2c_crs*)context;

	TRACE("_ScanParseCallback: res type %d\n", res->Type);

	if (res->Type == ACPI_RESOURCE_TYPE_GPIO) {
		if (res->Data.Gpio.ConnectionType == ACPI_RESOURCE_GPIO_TYPE_INT) {
			if (gACPI->get_handle(ACPI_ROOT_OBJECT,
					res->Data.Gpio.ResourceSource.StringPtr, &crs->gpio_handle) != B_OK) {
				crs->gpio_handle = NULL;
			} else {
				crs->gpio_pin = res->Data.Gpio.PinTable[0];
				crs->irq_triggering = res->Data.Gpio.Triggering;
				crs->irq_polarity = res->Data.Gpio.Polarity;
			}
		}
	} else if (res->Type == ACPI_RESOURCE_TYPE_IRQ) {
		crs->irq = res->Data.Irq.Interrupts[0];
		crs->irq_triggering = res->Data.Irq.Triggering;
		crs->irq_polarity = res->Data.Irq.Polarity;
		crs->irq_shareable = res->Data.Irq.Shareable;
		TRACE("_ScanParseCallback: ACPI_RESOURCE_TYPE_IRQ %x %x %x\n", crs->irq,
			crs->irq_triggering, crs->irq_polarity);
	} else if (res->Type == ACPI_RESOURCE_TYPE_EXTENDED_IRQ) {
		crs->irq = res->Data.ExtendedIrq.Interrupts[0];
		crs->irq_triggering = res->Data.ExtendedIrq.Triggering;
		crs->irq_polarity = res->Data.ExtendedIrq.Polarity;
		crs->irq_shareable = res->Data.ExtendedIrq.Shareable;
		TRACE("_ScanParseCallback: ACPI_RESOURCE_TYPE_EXTENDED_IRQ %x %x %x\n", crs->irq,
			crs->irq_triggering, crs->irq_polarity);
	}

	return B_OK;
}


static status_t
i2c_init_device(device_node *node, void **_device)
{
	CALLED();
	I2CBus* bus;

	{
		device_node *parent = gDeviceManager->get_parent_node(node);
		gDeviceManager->get_driver(parent, NULL, (void **)&bus);
		gDeviceManager->put_node(parent);
	}

	uint16 slaveAddress;
	if (gDeviceManager->get_attr_uint16(node, I2C_DEVICE_SLAVE_ADDR_ITEM,
		&slaveAddress, false) != B_OK) {
		return B_ERROR;
	}
	acpi_handle handle;
	if (gDeviceManager->get_attr_uint64(node, ACPI_DEVICE_HANDLE_ITEM,
		(uint64*)&handle, false) != B_OK) {
		handle = 0;
	}


	I2CDevice *device = new(std::nothrow) I2CDevice(node, bus, slaveAddress, handle);
	if (device == NULL)
		return B_NO_MEMORY;

	status_t result = device->InitCheck();
	if (result != B_OK) {
		ERROR("failed to set up i2c device object\n");
		return result;
	}

	*_device = device;

	return B_OK;
}


static void
i2c_uninit_device(void *_device)
{
	CALLED();
	I2CDevice *device = (I2CDevice *)_device;
	delete device;
}


static void
i2c_device_removed(void *_device)
{
	CALLED();
	//I2CDevice *device = (I2CDevice *)_device;
}


static status_t
i2c_exec_command(i2c_device _device, i2c_op op, const void *cmdBuffer,
	size_t cmdLength, void* dataBuffer, size_t dataLength)
{
	I2CDevice *device = (I2CDevice *)_device;
	return device->ExecCommand(op, cmdBuffer, cmdLength, dataBuffer, dataLength);
}


static status_t
i2c_acquire_bus(i2c_device _device)
{
	I2CDevice *device = (I2CDevice *)_device;
	return device->AcquireBus();
}


static void
i2c_release_bus(i2c_device _device)
{
	I2CDevice *device = (I2CDevice *)_device;
	return device->ReleaseBus();
}


static status_t
i2c_intr_establish(i2c_device _device, interrupt_handler handler, void* data)
{
	I2CDevice *device = (I2CDevice *)_device;
	return device->IntrEstablish(handler, data);
}


static status_t
std_ops(int32 op, ...)
{
	switch (op) {
		case B_MODULE_INIT:
		{
			// Link to I2C bus.
			// I2C device driver must have I2C bus loaded, but it calls its
			// functions directly instead via official interface, so this
			// pointer is never read.
			module_info *dummy;
			return get_module(I2C_BUS_MODULE_NAME, &dummy);
		}
		case B_MODULE_UNINIT:
			return put_module(I2C_BUS_MODULE_NAME);

		default:
			return B_ERROR;
	}
}


i2c_device_interface gI2CDeviceModule = {
	{
		{
			I2C_DEVICE_MODULE_NAME,
			0,
			std_ops
		},

		NULL,	// supported devices
		NULL,	// register node
		i2c_init_device,
		(void (*)(void *)) i2c_uninit_device,
		NULL,	// register child devices
		NULL,	// rescan
		(void (*)(void *)) i2c_device_removed
	},
	i2c_exec_command,
	i2c_acquire_bus,
	i2c_release_bus,
	i2c_intr_establish,
};
