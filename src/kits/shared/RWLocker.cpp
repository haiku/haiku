/*
 * Copyright 2026, Haiku, Inc. All rights reserved.
 * Distributed under the terms of the MIT License.
 */

#include "RWLocker.h"

RWLocker::RWLocker()
{
	rw_lock_init(this, NULL);
}

RWLocker::RWLocker(const char* name)
{
	rw_lock_init(this, name);
}

RWLocker::~RWLocker()
{
	rw_lock_write_lock(this);
	rw_lock_destroy(this);
}


bool
RWLocker::ReadLock()
{
	return rw_lock_read_lock(this) == B_OK;
}


void
RWLocker::ReadUnlock()
{
	rw_lock_read_unlock(this);
}


bool
RWLocker::WriteLock()
{
	return rw_lock_write_lock(this) == B_OK;
}


void
RWLocker::WriteUnlock()
{
	rw_lock_write_unlock(this);
}
