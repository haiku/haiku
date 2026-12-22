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


static int64 sCyclesPerMicrosecond = 1;


void
fallback_spin(bigtime_t microseconds)
{
	int64 start = x86_read_msr(IA32_MSR_TSC);
	while ((int64)x86_read_msr(IA32_MSR_TSC) - start <= microseconds * sCyclesPerMicrosecond)
		asm volatile("pause");
}


void
arch_timer_init(void)
{
	hpet_init();
	if (gHPET == NULL) {
		int64 start = x86_read_msr(IA32_MSR_TSC);
		kBootServices->Stall(100);
		int64 end = x86_read_msr(IA32_MSR_TSC);
		if (end - start >= 100)
			sCyclesPerMicrosecond = (end - start) / 100;
	}
}
