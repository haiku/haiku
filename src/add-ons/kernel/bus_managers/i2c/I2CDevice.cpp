/*
 * Copyright 2020, Jérôme Duval, jerome.duval@gmail.com.
 * Distributed under the terms of the MIT License.
 */


#include "I2CPrivate.h"

extern "C" {
#	include "acpi.h"
}


I2CDevice::I2CDevice(device_node *node, I2CBus* bus, i2c_addr slaveAddress, acpi_handle handle)
	:
	fNode(node),
	fBus(bus),
	fSlaveAddress(slaveAddress)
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
	CALLED();
	return fBus->ExecCommand(op, fSlaveAddress, cmdBuffer, cmdLength,
		dataBuffer, dataLength);
}


status_t
I2CDevice::AcquireBus()
{
	CALLED();
	return fBus->AcquireBus();
}


void
I2CDevice::ReleaseBus()
{
	CALLED();
	fBus->ReleaseBus();
}


/*static*/ acpi_status
I2CDevice::_ScanParseCallback(ACPI_RESOURCE *res, void *context)
{
	struct i2c_crs* crs = (struct i2c_crs*)context;

	TRACE("_ScanParseCallback: res type %x\n", res->Type);

	if (res->Type == ACPI_RESOURCE_TYPE_GPIO) {
		if (res->Data.Gpio.ConnectionType == ACPI_RESOURCE_GPIO_TYPE_INT) {
			if (ACPI_FAILURE(gACPI->get_handle(ACPI_ROOT_OBJECT,
				res->Data.Gpio.ResourceSource.StringPtr, &crs->gpio_handle))) {
				crs->gpio_handle = NULL;
			} else {
				crs->gpio_pin = res->Data.Gpio.PinTable[0];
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
};
