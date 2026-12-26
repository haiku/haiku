/*
 * Copyright 2009, Michael Lotz, mmlr@mlotz.ch.
 * Copyright 2008-2011, Ingo Weinhold, ingo_weinhold@gmx.de.
 * Copyright 2026, Haiku, Inc. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include <locks.h>

#include <OS.h>

#include <syscalls.h>
#include <user_thread.h>


typedef struct rw_lock_waiter {
	thread_id		thread;
	rw_lock_waiter*	next;		// next in queue
	rw_lock_waiter*	last;		// last in queue (valid for the first in queue)
	bool			writer;
} rw_lock_waiter;

#define RW_LOCK_WRITER_COUNT_BASE	0x10000


static status_t
rw_lock_wait(rw_lock *lock, bool writer, MutexLocker& locker)
{
	// enqueue in waiter list
	rw_lock_waiter waiter;
	waiter.thread = find_thread(NULL);
	waiter.next = NULL;
	waiter.writer = writer;

	if (lock->waiters != NULL)
		lock->waiters->last->next = &waiter;
	else
		lock->waiters = &waiter;

	lock->waiters->last = &waiter;

	// block
	get_user_thread()->wait_status = 1;
	locker.Unlock();

	status_t result;
	do {
		result = _kern_block_thread(0, 0);
	} while (result == B_INTERRUPTED);

	locker.Lock();
	return result;
}


static int32
rw_lock_unblock(rw_lock *lock)
{
	// Check whether there are any waiting threads at all and whether anyone
	// has the write lock.
	rw_lock_waiter* waiter = lock->waiters;
	if (waiter == NULL || lock->holder >= 0)
		return 0;

	// writer at head of queue?
	if (waiter->writer) {
		if (lock->active_readers > 0 || lock->pending_readers > 0)
			return 0;

		// dequeue writer
		lock->waiters = waiter->next;
		if (lock->waiters != NULL)
			lock->waiters->last = waiter->last;

		lock->holder = waiter->thread;

		// unblock thread
		_kern_unblock_thread(waiter->thread, B_OK);
		waiter->thread = -1;

		return RW_LOCK_WRITER_COUNT_BASE;
	}

	// wake up one or more readers -- we unblock more than one reader at
	// a time to save trips to the kernel
	int32_t unblocked = 0;
	while (lock->waiters != NULL && !lock->waiters->writer) {
		static const int kMaxReaderUnblockCount = 128;
		thread_id readers[kMaxReaderUnblockCount];
		int readerCount = 0;

		while (readerCount < kMaxReaderUnblockCount
				&& (waiter = lock->waiters) != NULL && !waiter->writer) {
			// dequeue reader
			lock->waiters = waiter->next;
			if (lock->waiters != NULL)
				lock->waiters->last = waiter->last;

			unblocked++;
			readers[readerCount++] = waiter->thread;
		}

		if (readerCount > 0)
			_kern_unblock_threads(readers, readerCount, B_OK);
	}
	if (lock->count >= RW_LOCK_WRITER_COUNT_BASE)
		lock->active_readers += unblocked;

	return unblocked;
}


void
__rw_lock_init(rw_lock *lock, const char *name)
{
	rw_lock_init_etc(lock, name, 0);
}


void
__rw_lock_init_etc(rw_lock *lock, const char *name, uint32 flags)
{
	lock->waiters = NULL;
	lock->holder = -1;
	lock->count = 0;
	lock->owner_count = 0;
	lock->active_readers = 0;
	lock->pending_readers = 0;
	mutex_init_etc(&lock->lock, name, flags | MUTEX_FLAG_ADAPTIVE);
}


void
__rw_lock_destroy(rw_lock *lock)
{
	mutex_lock(&lock->lock);

	rw_lock_waiter *waiter = lock->waiters;
	while (waiter != NULL) {
		_kern_unblock_thread(waiter->thread, B_ERROR);
		waiter = waiter->next;
	}

	mutex_destroy(&lock->lock);
}


status_t
__rw_lock_read_trylock(rw_lock *lock)
{
	int32 count = atomic_get(&lock->count);
	while (count < RW_LOCK_WRITER_COUNT_BASE) {
		int32 result = atomic_test_and_set(&lock->count, count + 1, count);
		if (result == count)
			return B_OK;
		count = result;
	}
	return B_WOULD_BLOCK;
}


status_t
__rw_lock_read_lock(rw_lock *lock)
{
	int32 oldCount = atomic_add(&lock->count, 1);
	if (oldCount < RW_LOCK_WRITER_COUNT_BASE)
		return B_OK;

	MutexLocker locker(lock->lock);

	if (lock->holder == find_thread(NULL)) {
		lock->owner_count++;
		return B_OK;
	}

	// The writer that originally had the lock when we called atomic_add() might
	// already have gone and another writer could have overtaken us. In this
	// case the original writer set pending_readers, so we know that we don't
	// have to wait.
	if (lock->pending_readers > 0) {
		lock->pending_readers--;

		if (lock->count >= RW_LOCK_WRITER_COUNT_BASE)
			lock->active_readers++;

		return B_OK;
	}

	return rw_lock_wait(lock, false, locker);
}


status_t
__rw_lock_read_unlock(rw_lock *lock)
{
	int32 oldCount = atomic_add(&lock->count, -1);
	if (oldCount < RW_LOCK_WRITER_COUNT_BASE)
		return B_OK;

	MutexLocker locker(lock->lock);

	// If we're still holding the write lock or if there are other readers,
	// no-one can be woken up.
	if (lock->holder == find_thread(NULL)) {
		lock->owner_count--;
		return B_OK;
	}

	if (--lock->active_readers > 0)
		return B_OK;

	if (lock->active_readers < 0) {
		debugger("rw_lock not read locked");
		lock->active_readers = 0;
		return B_ERROR;
	}

	rw_lock_unblock(lock);
	return B_OK;
}


status_t
__rw_lock_write_trylock(rw_lock *lock)
{
	MutexLocker locker(lock->lock);

	// If we're already the lock holder, we just need to increment the owner
	// count.
	thread_id thread = find_thread(NULL);
	if (lock->holder == thread) {
		lock->owner_count += RW_LOCK_WRITER_COUNT_BASE;
		return B_OK;
	}

	if (atomic_test_and_set(&lock->count, RW_LOCK_WRITER_COUNT_BASE, 0) != 0)
		return B_WOULD_BLOCK;

	lock->holder = find_thread(NULL);
	lock->owner_count = RW_LOCK_WRITER_COUNT_BASE;
	return B_OK;
}


status_t
__rw_lock_write_lock(rw_lock *lock)
{
	MutexLocker locker(lock->lock);

	// If we're already the lock holder, we just need to increment the owner
	// count.
	thread_id thread = find_thread(NULL);
	if (lock->holder == thread) {
		lock->owner_count += RW_LOCK_WRITER_COUNT_BASE;
		return B_OK;
	}

	// announce our claim
	int32 oldCount = atomic_add(&lock->count, RW_LOCK_WRITER_COUNT_BASE);

	if (oldCount == 0) {
		// No-one else held a read or write lock, so it's ours now.
		lock->holder = thread;
		lock->owner_count = RW_LOCK_WRITER_COUNT_BASE;
		return B_OK;
	}

	// We have to wait. If we're the first writer, note the current reader
	// count.
	if (oldCount < RW_LOCK_WRITER_COUNT_BASE)
		lock->active_readers = oldCount - lock->pending_readers;

	status_t status = rw_lock_wait(lock, true, locker);
	if (status == B_OK) {
		if (lock->holder != find_thread(NULL)) {
			debugger("write locked but holder not set");
			return B_ERROR;
		}
		lock->owner_count = RW_LOCK_WRITER_COUNT_BASE;
	}

	return status;
}


status_t
__rw_lock_write_unlock(rw_lock *lock)
{
	MutexLocker locker(lock->lock);

	if (lock->holder != find_thread(NULL)) {
		debugger("rw_lock not write locked");
		return B_ERROR;
	}

	lock->owner_count -= RW_LOCK_WRITER_COUNT_BASE;
	if (lock->owner_count >= RW_LOCK_WRITER_COUNT_BASE)
		return B_OK;

	// We gave up our last write lock -- clean up and unblock waiters.
	int32 readerCount = lock->owner_count;
	lock->holder = -1;
	lock->owner_count = 0;

	int32 newCount = atomic_add(&lock->count, -RW_LOCK_WRITER_COUNT_BASE)
		- RW_LOCK_WRITER_COUNT_BASE;

	if (newCount != 0) {
		// If writers are waiting, take over our reader count.
		if (newCount >= RW_LOCK_WRITER_COUNT_BASE) {
			lock->active_readers = readerCount;
			rw_lock_unblock(lock);
		} else {
			// No waiting writer, but there are one or more readers. We will
			// unblock all waiting readers -- that's the easy part -- and must
			// also make sure that all readers that haven't entered the critical
			// section yet, won't start to wait. Otherwise a writer overtaking
			// such a reader will correctly start to wait, but the reader,
			// seeing the writer count > 0, would also start to wait. We set
			// pending_readers to the number of readers that are still expected
			// to enter the critical section.
			lock->pending_readers = newCount - readerCount
				- rw_lock_unblock(lock);
		}
	}

	return B_OK;
}
