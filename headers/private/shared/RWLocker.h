/*
 * Copyright 2026, Haiku, Inc. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef RW_LOCKER_H
#define RW_LOCKER_H

#include <OS.h>

#include "locks.h"


class RWLocker : public rw_lock {
public:
								RWLocker();
								RWLocker(const char* name);
	virtual						~RWLocker();

			bool				ReadLock();
			void				ReadUnlock();

			bool				WriteLock();
			void				WriteUnlock();
};

typedef ReadLocker AutoReadLocker;
typedef WriteLocker AutoWriteLocker;


#endif	// RW_LOCKER_H
