/*
 * Copyright 2008-2011, Ingo Weinhold, ingo_weinhold@gmx.de.
 * Copyright 2022-2026, Haiku, Inc. All rights reserved.
 * Distributed under the terms of the MIT License.
 */

#include <pthread.h>

#include <new>

#include <Debug.h>

#include <AutoLocker.h>
#include <syscalls.h>
#include <time_private.h>
#include <user_mutex_defs.h>
#include <user_thread.h>
#include <util/DoublyLinkedList.h>

#include "pthread_private.h"


#define RWLOCK_FLAG_SHARED	0x01


struct Waiter : DoublyLinkedListLinkImpl<Waiter> {
	Waiter(bool writer)
		:
		userThread(get_user_thread()),
		thread(find_thread(NULL)),
		writer(writer),
		queued(false)
	{
	}

	user_thread*	userThread;
	thread_id		thread;
	status_t		status;
	bool			writer;
	bool			queued;
};

typedef DoublyLinkedList<Waiter> WaiterList;


struct SharedRWLock {
	uint32_t	flags;
	int32_t		owner;
	int32_t		sem;

	static const int32_t kMaxReaderCount = 1000000;

	status_t Init()
	{
		flags = RWLOCK_FLAG_SHARED;
		owner = -1;
		sem = create_sem(kMaxReaderCount, "pthread rwlock");

		return sem >= 0 ? B_OK : EAGAIN;
	}

	status_t Destroy()
	{
		if (sem < 0)
			return B_BAD_VALUE;
		return delete_sem(sem) == B_OK ? B_OK : B_BAD_VALUE;
	}

	status_t ReadLock(uint32 flags, bigtime_t timeout)
	{
		status_t status;
		do {
			status = acquire_sem_etc(sem, 1, flags, timeout);
		} while (status == B_INTERRUPTED);
		return status;
	}

	status_t WriteLock(uint32 flags, bigtime_t timeout)
	{
		status_t status;
		do {
			status = acquire_sem_etc(sem, kMaxReaderCount, flags, timeout);
		} while (status == B_INTERRUPTED);
		if (status == B_OK)
			owner = find_thread(NULL);
		return status;
	}

	status_t Unlock()
	{
		if (find_thread(NULL) == owner) {
			owner = -1;
			return release_sem_etc(sem, kMaxReaderCount, 0);
		} else
			return release_sem(sem);
	}
};


struct LocalRWLock {
	uint32_t	flags;
	int32		holder;
	int32		mutex;
	int32		count;
	int32		_unused;
	int16		active_readers;
					// only > 0 while a writer is waiting
	int16		pending_readers;
					// Number of readers that have already
					// incremented "count", but have not yet started
					// to wait at the time the last writer unlocked.
	WaiterList	waiters;

	static const int32_t kWriterCountBase = 0x10000;
	static const int32_t kMaxUnsuccessfulSpins = 40;

	status_t Init()
	{
		flags = 0;
		holder = -1;
		mutex = 0;
		count = 0;
		active_readers = 0;
		pending_readers = 0;
		new(&waiters) WaiterList;

		return B_OK;
	}

	status_t Destroy()
	{
		Locker locker(this);
		if (count > 0 || waiters.Head() != NULL)
			return EBUSY;
		return B_OK;
	}

	bool StructureLock()
	{
		// Enter critical section: lock the mutex
		uint32 count = 0;
		int32 oldValue;
		while (true) {
			oldValue = atomic_test_and_set(&mutex, B_USER_MUTEX_LOCKED, 0);
			if (oldValue == 0)
				return true;

			if (++count >= kMaxUnsuccessfulSpins || (oldValue & B_USER_MUTEX_WAITING) != 0)
				break;
			_kern_thread_yield();
		}

		// we have to call the kernel
		status_t status;
		do {
			status = _kern_mutex_lock(&mutex, NULL, 0, 0);
		} while (status == B_INTERRUPTED);

		return status == B_OK;
	}

	void StructureUnlock()
	{
		// Exit critical section: unlock the mutex
		int32 status = atomic_and((int32*)&mutex, ~(int32)B_USER_MUTEX_LOCKED);
		if ((status & B_USER_MUTEX_WAITING) != 0)
			_kern_mutex_unblock((int32*)&mutex, 0);
	}

	status_t ReadLock(uint32 flags, bigtime_t timeout)
	{
		int32 oldCount = atomic_add(&count, 1);
		if (oldCount < kWriterCountBase)
			return B_OK;

		Locker locker(this);

		// The writer that originally had the lock when we called atomic_add() might
		// already have gone and another writer could have overtaken us. In this
		// case the original writer set pending_readers, so we know that we don't
		// have to wait.
		if (pending_readers > 0) {
			pending_readers--;

			if (count >= kWriterCountBase)
				active_readers++;

			return B_OK;
		}

		return _Wait(false, flags, timeout);
	}

	status_t WriteLock(uint32 flags, bigtime_t timeout)
	{
		Locker locker(this);

		// announce our claim
		int32 oldCount = atomic_add(&count, kWriterCountBase);

		if (oldCount == 0) {
			// No-one else held a read or write lock, so it's ours now.
			holder = find_thread(NULL);
			return B_OK;
		}

		// We have to wait. If we're the first writer, note the current reader
		// count.
		if (oldCount < kWriterCountBase)
			active_readers = oldCount - pending_readers;

		return _Wait(true, flags, timeout);
	}

	status_t Unlock()
	{
		if (holder >= 0 && holder == find_thread(NULL))
			return _WriteUnlock();

		int32 newCount = atomic_add(&count, -1) - 1;
		if (newCount < kWriterCountBase)
			return B_OK;

		Locker locker(this);

		if (--active_readers > 0)
			return B_OK;

		_Unblock();
		return B_OK;
	}

private:
	status_t _WriteUnlock()
	{
		Locker locker(this);

		holder = -1;

		int32 newCount = atomic_add(&count, -kWriterCountBase) - kWriterCountBase;
		if (newCount == 0)
			return B_OK;

		if (newCount >= kWriterCountBase) {
			active_readers = 0;
			_Unblock();
		} else {
			// No waiting writer, but there are one or more readers. We will
			// unblock all waiting readers -- that's the easy part -- and must
			// also make sure that all readers that haven't entered the critical
			// section yet, won't start to wait. Otherwise a writer overtaking
			// such a reader will correctly start to wait, but the reader,
			// seeing the writer count > 0, would also start to wait. We set
			// pending_readers to the number of readers that are still expected
			// to enter the critical section.
			pending_readers = newCount - _Unblock();
		}
		return B_OK;
	}

	status_t _Wait(bool writer, uint32 flags, bigtime_t timeout)
	{
		if (holder >= 0 && holder == find_thread(NULL)) {
			atomic_add(&count, writer ? -kWriterCountBase : -1);
			return EDEADLK;
		}

		if (timeout == 0) {
			atomic_add(&count, writer ? -kWriterCountBase : -1);
			return B_TIMED_OUT;
		}

		Waiter waiter(writer);
		waiters.Add(&waiter);
		waiter.queued = true;
		waiter.userThread->wait_status = 1;

		status_t status;
		do {
			StructureUnlock();
			status = _kern_block_thread(flags, timeout);
			StructureLock();

			if (!waiter.queued)
				return waiter.status;
		} while (status == B_INTERRUPTED);

		// we're still queued, which means an error (timeout, interrupt)
		// occurred
		waiters.Remove(&waiter);

		atomic_add(&count, writer ? -kWriterCountBase : -1);
		return status;
	}

	int32_t _Unblock()
	{
		// Check whether there any waiting threads at all and whether anyone
		// has the write lock
		Waiter* waiter = waiters.Head();
		if (waiter == NULL || holder >= 0)
			return 0;

		// writer at head of queue?
		if (waiter->writer) {
			if (active_readers > 0 || pending_readers > 0)
				return 0;

			// dequeue writer
			waiter->status = B_OK;
			waiter->queued = false;
			waiters.Remove(waiter);
			holder = waiter->thread;

			if (waiter->userThread->wait_status > 0)
				_kern_unblock_thread(waiter->thread, B_OK);
			return kWriterCountBase;
		}

		// wake up one or more readers -- we unblock more than one reader at
		// a time to save trips to the kernel
		int32_t unblocked = 0;
		while (!waiters.IsEmpty() && !waiters.Head()->writer) {
			static const int kMaxReaderUnblockCount = 128;
			thread_id readers[kMaxReaderUnblockCount];
			int readerCount = 0;

			while (readerCount < kMaxReaderUnblockCount
					&& (waiter = waiters.Head()) != NULL && !waiter->writer) {
				waiter->status = B_OK;
				waiter->queued = false;
				waiters.Remove(waiter);
				unblocked++;

				if (waiter->userThread->wait_status > 0)
					readers[readerCount++] = waiter->thread;
			}

			if (readerCount > 0)
				_kern_unblock_threads(readers, readerCount, B_OK);
		}
		if (count >= kWriterCountBase)
			active_readers += unblocked;
		return unblocked;
	}

private:
	struct Locking {
		inline bool Lock(LocalRWLock* lockable)
		{
			return lockable->StructureLock();
		}

		inline void Unlock(LocalRWLock* lockable)
		{
			lockable->StructureUnlock();
		}
	};
	typedef AutoLocker<LocalRWLock, Locking> Locker;
};


static void inline
assert_dummy()
{
	STATIC_ASSERT(sizeof(pthread_rwlock_t) >= sizeof(SharedRWLock));
	STATIC_ASSERT(sizeof(pthread_rwlock_t) >= sizeof(LocalRWLock));
}


// #pragma mark - public lock functions


int
pthread_rwlock_init(pthread_rwlock_t* lock, const pthread_rwlockattr_t* _attr)
{
	pthread_rwlockattr* attr = _attr != NULL ? *_attr : NULL;
	bool shared = attr != NULL && (attr->flags & RWLOCK_FLAG_SHARED) != 0;

	if (shared)
		return ((SharedRWLock*)lock)->Init();
	else
		return ((LocalRWLock*)lock)->Init();
}


int
pthread_rwlock_destroy(pthread_rwlock_t* lock)
{
	if ((lock->_flags & RWLOCK_FLAG_SHARED) != 0)
		return ((SharedRWLock*)lock)->Destroy();
	else
		return ((LocalRWLock*)lock)->Destroy();
}


int
pthread_rwlock_rdlock(pthread_rwlock_t* lock)
{
	if ((lock->_flags & RWLOCK_FLAG_SHARED) != 0)
		return ((SharedRWLock*)lock)->ReadLock(0, B_INFINITE_TIMEOUT);
	else
		return ((LocalRWLock*)lock)->ReadLock(0, B_INFINITE_TIMEOUT);
}


int
pthread_rwlock_tryrdlock(pthread_rwlock_t* lock)
{
	status_t error;
	if ((lock->_flags & RWLOCK_FLAG_SHARED) != 0)
		error = ((SharedRWLock*)lock)->ReadLock(B_ABSOLUTE_REAL_TIME_TIMEOUT, 0);
	else
		error = ((LocalRWLock*)lock)->ReadLock(B_ABSOLUTE_REAL_TIME_TIMEOUT, 0);

	return error == B_TIMED_OUT ? EBUSY : error;
}


int
pthread_rwlock_clockrdlock(pthread_rwlock_t* lock, clockid_t clock_id,
	const struct timespec *abstime)
{
	bigtime_t timeout = 0;
	bool invalidTime = false;
	if (abstime == NULL || !timespec_to_bigtime(*abstime, timeout))
		invalidTime = true;

	uint32 flags = 0;
	if (timeout >= 0) {
		switch (clock_id) {
			case CLOCK_REALTIME:
				flags = B_ABSOLUTE_REAL_TIME_TIMEOUT;
				break;
			case CLOCK_MONOTONIC:
				flags = B_ABSOLUTE_TIMEOUT;
				break;
			default:
				return EINVAL;
		}
	}

	status_t error;
	if ((lock->_flags & RWLOCK_FLAG_SHARED) != 0)
		error = ((SharedRWLock*)lock)->ReadLock(flags, timeout);
	else
		error = ((LocalRWLock*)lock)->ReadLock(flags, timeout);

	if (error != B_OK && invalidTime)
		return EINVAL;
	return (error == B_TIMED_OUT) ? EBUSY : error;
}


int
pthread_rwlock_timedrdlock(pthread_rwlock_t* lock,
	const struct timespec *abstime)
{
	return pthread_rwlock_clockrdlock(lock, CLOCK_REALTIME, abstime);
}


int
pthread_rwlock_wrlock(pthread_rwlock_t* lock)
{
	if ((lock->_flags & RWLOCK_FLAG_SHARED) != 0)
		return ((SharedRWLock*)lock)->WriteLock(0, B_INFINITE_TIMEOUT);
	else
		return ((LocalRWLock*)lock)->WriteLock(0, B_INFINITE_TIMEOUT);
}


int
pthread_rwlock_trywrlock(pthread_rwlock_t* lock)
{
	status_t error;
	if ((lock->_flags & RWLOCK_FLAG_SHARED) != 0)
		error = ((SharedRWLock*)lock)->WriteLock(B_ABSOLUTE_REAL_TIME_TIMEOUT, 0);
	else
		error = ((LocalRWLock*)lock)->WriteLock(B_ABSOLUTE_REAL_TIME_TIMEOUT, 0);

	return error == B_TIMED_OUT ? EBUSY : error;
}


int
pthread_rwlock_clockwrlock(pthread_rwlock_t* lock, clockid_t clock_id,
	const struct timespec *abstime)
{
	bigtime_t timeout = 0;
	bool invalidTime = false;
	if (abstime == NULL || !timespec_to_bigtime(*abstime, timeout))
		invalidTime = true;

	uint32 flags = 0;
	if (timeout >= 0) {
		switch (clock_id) {
			case CLOCK_REALTIME:
				flags = B_ABSOLUTE_REAL_TIME_TIMEOUT;
				break;
			case CLOCK_MONOTONIC:
				flags = B_ABSOLUTE_TIMEOUT;
				break;
			default:
				return EINVAL;
		}
	}

	status_t error;
	if ((lock->_flags & RWLOCK_FLAG_SHARED) != 0)
		error = ((SharedRWLock*)lock)->WriteLock(flags, timeout);
	else
		error = ((LocalRWLock*)lock)->WriteLock(flags, timeout);

	if (error != B_OK && invalidTime)
		return EINVAL;
	return (error == B_TIMED_OUT) ? EBUSY : error;
}


int
pthread_rwlock_timedwrlock(pthread_rwlock_t* lock,
	const struct timespec *abstime)
{
	return pthread_rwlock_clockwrlock(lock, CLOCK_REALTIME, abstime);
}


int
pthread_rwlock_unlock(pthread_rwlock_t* lock)
{
	if ((lock->_flags & RWLOCK_FLAG_SHARED) != 0)
		return ((SharedRWLock*)lock)->Unlock();
	else
		return ((LocalRWLock*)lock)->Unlock();
}


// #pragma mark - public attribute functions


int
pthread_rwlockattr_init(pthread_rwlockattr_t* _attr)
{
	pthread_rwlockattr* attr = (pthread_rwlockattr*)malloc(
		sizeof(pthread_rwlockattr));
	if (attr == NULL)
		return B_NO_MEMORY;

	attr->flags = 0;
	*_attr = attr;

	return 0;
}


int
pthread_rwlockattr_destroy(pthread_rwlockattr_t* _attr)
{
	pthread_rwlockattr* attr = *_attr;

	free(attr);
	return 0;
}


int
pthread_rwlockattr_getpshared(const pthread_rwlockattr_t* _attr, int* shared)
{
	pthread_rwlockattr* attr = *_attr;

	*shared = (attr->flags & RWLOCK_FLAG_SHARED) != 0
		? PTHREAD_PROCESS_SHARED : PTHREAD_PROCESS_PRIVATE;
	return 0;
}


int
pthread_rwlockattr_setpshared(pthread_rwlockattr_t* _attr, int shared)
{
	pthread_rwlockattr* attr = *_attr;

	if (shared == PTHREAD_PROCESS_SHARED)
		attr->flags |= RWLOCK_FLAG_SHARED;
	else
		attr->flags &= ~RWLOCK_FLAG_SHARED;

	return 0;
}
