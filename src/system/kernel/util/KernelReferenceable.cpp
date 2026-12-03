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


bool
KernelReferenceable::TryAcquireReference()
{
	int32 count;
	do {
		count = atomic_get(&fReferenceCount);
		if (count == 0)
			return false;
		ASSERT(count >= 0);
	} while (atomic_test_and_set(&fReferenceCount, count + 1, count) != count);

	return true;
}


void
KernelReferenceable::LastReferenceReleased()
{
	if (are_interrupts_enabled())
		delete this;
	else
		deferred_delete(this);
}
