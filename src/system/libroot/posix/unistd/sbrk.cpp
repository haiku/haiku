/*
 * Copyright 2026, Haiku, Inc. All rights reserved.
 * Distributed under the terms of the MIT License.
 */

#include <unistd.h>
#include <OS.h>

#include <errno_private.h>
#include <syscalls.h>


// On 32-bit systems, we likely won't be able to reserve the default amount,
// so we need to specify a minimum reservation amount, too.
static const size_t kDefaultReserveAddressSpace = 1 * 1024 * 1024 * 1024;
static const size_t kMinimumReserveAddressSpace = 256 * 1024 * 1024;

static uint8* sBreak = NULL;
static size_t sBreakSize = 0;

#define ROUNDUP(x, y)		(((x) + (y) - 1) / (y) * (y))


void*
sbrk(intptr_t increment)
{
	ssize_t newSize = sBreakSize + increment;
	if (newSize < 0)
		newSize = 0;

	if (sBreak != NULL && newSize == (size_t)sBreakSize)
		return (sBreak + sBreakSize);

	const ssize_t sizeDifference = newSize - sBreakSize;
	size_t areaSize = ROUNDUP(newSize, B_PAGE_SIZE);
	if (areaSize == 0)
		areaSize = B_PAGE_SIZE;

	if (sBreak == NULL) {
		void* address = NULL;
		size_t reserveAddressSpace = kDefaultReserveAddressSpace;
		while (reserveAddressSpace >= kMinimumReserveAddressSpace) {
			_kern_reserve_address_range((addr_t*)&address,
				B_RANDOMIZED_ANY_ADDRESS, reserveAddressSpace);
			if (address != NULL)
				break;

			reserveAddressSpace -= kMinimumReserveAddressSpace;
		}

		if (address == NULL) {
			__set_errno(ENOMEM);
			return NULL;
		}

		area_id area = create_area("sbrk", &address, B_EXACT_ADDRESS, areaSize,
			B_NO_LOCK, B_READ_AREA | B_WRITE_AREA);
		if (area < 0) {
			__set_errno(area);
			return NULL;
		}

		sBreak = (uint8*)address;
	} else if (areaSize != ROUNDUP(sBreakSize, B_PAGE_SIZE)) {
		status_t status = resize_area(area_for(sBreak), areaSize);
		if (status != B_OK) {
			__set_errno(status);
			return NULL;
		}
	}

	void* oldEnd = sBreak + sBreakSize;
	sBreakSize += sizeDifference;
	return oldEnd;
}


extern "C" int
brk(void*)
{
	// We don't actually place the "sbrk" area at the end of the program data segment,
	// so any applications that depend on it being there can't work.
	__set_errno(ENOMEM);
	return -1;
}
