/*
 * Copyright 2011, Ingo Weinhold, ingo_weinhold@gmx.de.
 * Distributed under the terms of the MIT License.
 */
#ifndef _KERNEL_UTIL_KERNEL_REFERENCEABLE_H
#define _KERNEL_UTIL_KERNEL_REFERENCEABLE_H


#include <Referenceable.h>
#include <kernel/heap.h>

#include "kernel_debug_config.h"


namespace BKernel {


struct KernelReferenceable : BReferenceable, DeferredDeletable {
public:
#if KDEBUG
			int32				AcquireReference();
#endif
			bool				TryAcquireReference();

protected:
	virtual	void				LastReferenceReleased();
};


}	// namespace BKernel


using BKernel::KernelReferenceable;


#endif	/* _KERNEL_UTIL_KERNEL_REFERENCEABLE_H */
