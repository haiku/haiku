/*
 * Copyright 2011, Ingo Weinhold, ingo_weinhold@gmx.de.
 * Copyright 2026, Haiku, Inc. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include <util/KernelReferenceable.h>

#include <debug.h>
#include <interrupts.h>


#if KDEBUG
int32
KernelReferenceable::AcquireReference()
{
	int32 previousCount = BReferenceable::AcquireReference();
	ASSERT(previousCount > 0);
	return previousCount;
}
#endif


void
KernelReferenceable::LastReferenceReleased()
{
	if (are_interrupts_enabled())
		delete this;
	else
		deferred_delete(this);
}
