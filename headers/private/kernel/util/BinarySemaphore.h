/*
 * Copyright 2010, Ingo Weinhold, ingo_weinhold@gmx.de.
 * Copyright 2026, Haiku, Inc. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef KERNEL_UTIL_BINARY_SEMAPHORE_H
#define KERNEL_UTIL_BINARY_SEMAPHORE_H


#include <condition_variable.h>
#include <util/AutoLock.h>


struct BinarySemaphore {
	void Init(const char* name)
	{
		B_INITIALIZE_SPINLOCK(&fLock);
		fActivated = false;
		fCondition.Init(this, name);
	}

	bool Wait(bigtime_t timeout, bool clearActivated)
	{
		InterruptsSpinLocker locker(fLock);
		if (clearActivated)
			fActivated = false;
		else if (fActivated)
			return true;

		ConditionVariableEntry entry;
		fCondition.Add(&entry);

		locker.Unlock();

		return entry.Wait(B_RELATIVE_TIMEOUT, timeout) == B_OK;
	}

	void WakeUp()
	{
		if (fActivated)
			return;

		InterruptsSpinLocker locker(fLock);
		fActivated = true;
		fCondition.NotifyOne();
	}

	void ClearActivated()
	{
		InterruptsSpinLocker locker(fLock);
		fActivated = false;
	}

private:
	spinlock			fLock;
	bool				fActivated;
	ConditionVariable	fCondition;
};


#endif	// KERNEL_UTIL_BINARY_SEMAPHORE_H
