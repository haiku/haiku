/*
 * Copyright 2021-2022 Haiku, Inc. All rights reserved.
 * Released under the terms of the MIT License.
 *
 * Copyright 2008, Dustin Howett, dustin.howett@gmail.com. All rights reserved.
 * Distributed under the terms of the MIT License.
 *
 * Copyright 2001, Travis Geiselbrecht. All rights reserved.
 * Distributed under the terms of the NewOS License.
 */


#include "arch_timer.h"
#include "efi_platform.h"

#include <boot/arch/x86/arch_cpu.h>
#include <boot/arch/x86/arch_hpet.h>

#define IA32_MSR_TSC 0x10


static int64 sTicksPerMicrosecond = 1;


void
tsc_spin(bigtime_t usecs)
{
	uint64 until = x86_read_msr(IA32_MSR_TSC) + usecs * sTicksPerMicrosecond;
	while (x86_read_msr(IA32_MSR_TSC) < until)
		asm volatile("pause");
}


void
arch_timer_init(void)
{
	hpet_init();

	// If there's no HPET, get an approximate calibration of the TSC instead.
	if (gHPET == NULL) {
		int64 start = x86_read_msr(IA32_MSR_TSC);
		kBootServices->Stall(100);
		int64 difference = x86_read_msr(IA32_MSR_TSC) - start;
		if (difference >= 100)
			sTicksPerMicrosecond = difference / 100;
	}
}
