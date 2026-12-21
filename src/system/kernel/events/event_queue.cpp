/*
 * Copyright 2015, Hamish Morrison, hamishm53@gmail.com.
 * Copyright 2023-2026, Haiku, Inc. All rights reserved.
 * Distributed under the terms of the MIT License.
 */

#include <event_queue.h>

#include <OS.h>

#include <AutoDeleter.h>

#include <fs/fd.h>
#include <port.h>
#include <sem.h>
#include <syscalls.h>
#include <syscall_restart.h>
#include <thread.h>
#include <util/AutoLock.h>
#include <util/AVLTree.h>
#include <util/DoublyLinkedList.h>
#include <AutoDeleterDrivers.h>
#include <StackOrHeapArray.h>
#include <wait_for_objects.h>

#include "select_ops.h"
#include "select_sync.h"


enum {
	B_EVENT_QUEUED			= (1 << 29),
	B_EVENT_DELETING		= (1 << 30),
	/* (signed) */
	B_EVENT_PRIVATE_MASK	= (0xf0000000)
};


#define EVENT_BEHAVIOR(events) ((events) & (B_EVENT_LEVEL_TRIGGERED | B_EVENT_ONE_SHOT))
#define USER_EVENTS(events) ((events) & ~B_EVENT_PRIVATE_MASK)

#define B_EVENT_NON_MASKABLE SELECT_OUTPUT_ONLY_FLAGS



struct select_event : select_info, AVLTreeNode,
		DoublyLinkedListLinkImpl<select_event> {
	int32				object;
	uint16				type;
	uint32				behavior;
	void*				user_data;
};


struct EventQueueTreeDefinition {
	typedef struct {
		int32 object;
		uint16 type;
	} 						Key;
	typedef select_event	Value;

	AVLTreeNode* GetAVLTreeNode(Value* value) const
	{
		return value;
	}

	Value* GetValue(AVLTreeNode* node) const
	{
		return static_cast<Value*>(node);
	}

	int Compare(Key a, const Value* b) const
	{
		if (a.object != b->object)
			return a.object - b->object;
		else
			return a.type - b->type;
	}

	int Compare(const Value* a, const Value* b) const
	{
		if (a->object != b->object)
			return a->object - b->object;
		else
			return a->type - b->type;
	}
};


//	#pragma mark -- EventQueue implementation


class EventQueue : public select_sync {
public:
						EventQueue(bool kernel);
						~EventQueue();

	void				Closed();

	status_t			Select(int32 object, uint16 type, int32* events, void* userData);
	status_t			Query(int32 object, uint16 type, uint32* selectedEvents, void** userData);
	status_t			Deselect(int32 object, uint16 type);

	status_t			Notify(select_info* info, uint16 events);

	ssize_t				Wait(event_wait_info* infos, int numInfos,
							int32 flags, bigtime_t timeout);

private:
	status_t			_SelectLocked(int32 object, uint16 type, int32* events, void* userData);
	status_t			_DeselectLocked(int32 object, uint16 type);

	void				_Notify(select_event* event, uint16 events);
	status_t			_DeselectEvent(select_event* event);

	ssize_t				_DequeueEvents(event_wait_info* infos, int numInfos);

	select_event*		_GetEventLocked(int32 object, uint16 type);

private:
	typedef AVLTree<EventQueueTreeDefinition> EventTree;
	typedef DoublyLinkedList<select_event> EventList;

	//! "Outer" lock: Held while performing any operations on the object,
	//! including dequeueing events.
	mutex				fLock;

	bool				fKernel;
	bool				fClosing;

	spinlock			fEventsLock;
	EventList			fEventList;
	EventTree			fEventTree;

	//! Notified when events are available on the queue.
	ConditionVariable	fQueueCondition;
};


EventQueue::EventQueue(bool kernel)
	:
	fKernel(kernel),
	fClosing(false),
	fEventsLock(B_SPINLOCK_INITIALIZER)
{
	mutex_init(&fLock, "event_queue lock");
	fQueueCondition.Init(this, "evtq wait");
}


EventQueue::~EventQueue()
{
	mutex_lock(&fLock);
	ASSERT(fClosing);

	InterruptsSpinLocker eventsLock(fEventsLock);
	while (select_event* event = fEventTree.RootNode()) {
		atomic_or(&event->events, B_EVENT_DELETING);
		eventsLock.Unlock();

		_DeselectEvent(event);

		eventsLock.Lock();
		if ((event->events & B_EVENT_INVALID) != 0)
			fEventTree.Remove(event);
		if ((event->events & B_EVENT_QUEUED) != 0)
			fEventList.Remove(event);

		eventsLock.Unlock();
		delete event;
		eventsLock.Lock();
	}
	ASSERT(fEventTree.IsEmpty());
	eventsLock.Unlock();

	EventList::Iterator listIter = fEventList.GetIterator();
	while (listIter.HasNext()) {
		select_event* event = listIter.Next();

		// We already removed all events in the tree from this list.
		// The only remaining events will be INVALID ones already deselected.
		delete event;
	}

	mutex_destroy(&fLock);
}


void
EventQueue::Closed()
{
	MutexLocker locker(fLock);

	fClosing = true;
	locker.Unlock();

	// Wake up all waiters
	fQueueCondition.NotifyAll(B_FILE_ERROR);
}


status_t
EventQueue::Select(int32 object, uint16 type, int32* _events, void* userData)
{
	MutexLocker locker(fLock);
	return _SelectLocked(object, type, _events, userData);
}


status_t
EventQueue::_SelectLocked(int32 object, uint16 type, int32* _events, void* userData)
{
	ASSERT_LOCKED_MUTEX(&fLock);

	const uint32 events = *_events;

	select_event* event = _GetEventLocked(object, type);
	if (event != NULL) {
		if ((event->selected_events | event->behavior)
				== (USER_EVENTS(events) | B_EVENT_NON_MASKABLE))
			return B_OK;

		// Rather than try to reuse the event object, which would be complicated
		// and error-prone, perform a full de-selection and then re-selection.
		status_t status = _DeselectLocked(object, type);
		if (status != B_OK)
			return status;
	}

	event = new(std::nothrow) select_event;
	if (event == NULL)
		return B_NO_MEMORY;
	ObjectDeleter<select_event> eventDeleter(event);

	event->sync = this;
	event->object = object;
	event->type = type;
	event->behavior = EVENT_BEHAVIOR(events);
	event->user_data = userData;
	event->events = 0;

	InterruptsSpinLocker eventsLocker(fEventsLock);
	status_t result = fEventTree.Insert(event);
	if (result != B_OK)
		return result;

	eventsLocker.Unlock();
	event->selected_events = USER_EVENTS(events) | B_EVENT_NON_MASKABLE;
	status_t status = select_object(event->type, event->object, event, fKernel);
	eventsLocker.Lock();

	if (status < 0) {
		if ((event->events & B_EVENT_INVALID) == 0)
			fEventTree.Remove(event);
		if ((event->events & B_EVENT_QUEUED) != 0)
			fEventList.Remove(event);
		eventsLocker.Unlock();
		return status;
	}

	eventDeleter.Detach();

	*_events &= event->selected_events | event->behavior;
	return B_OK;
}


status_t
EventQueue::Query(int32 object, uint16 type, uint32* selectedEvents, void** userData)
{
	MutexLocker locker(fLock);

	select_event* event = _GetEventLocked(object, type);
	if (event == NULL)
		return B_ENTRY_NOT_FOUND;

	*selectedEvents = event->selected_events | event->behavior;
	*userData = event->user_data;

	return B_OK;
}


status_t
EventQueue::Deselect(int32 object, uint16 type)
{
	MutexLocker locker(fLock);
	return _DeselectLocked(object, type);
}


status_t
EventQueue::_DeselectLocked(int32 object, uint16 type)
{
	ASSERT_LOCKED_MUTEX(&fLock);

	select_event* event = _GetEventLocked(object, type);
	if (event == NULL)
		return B_ENTRY_NOT_FOUND;

	ASSERT((event->events & B_EVENT_DELETING) == 0);
	atomic_or(&event->events, B_EVENT_DELETING);

	_DeselectEvent(event);

	InterruptsSpinLocker eventsLocker(fEventsLock);
	if ((event->events & B_EVENT_INVALID) == 0)
		fEventTree.Remove(event);
	if ((event->events & B_EVENT_QUEUED) != 0)
		fEventList.Remove(event);
	eventsLocker.Unlock();

	delete event;
	return B_OK;
}


status_t
EventQueue::_DeselectEvent(select_event* event)
{
	return deselect_object(event->type, event->object, event, fKernel);
}


status_t
EventQueue::Notify(select_info* info, uint16 events)
{
	select_event* event = static_cast<select_event*>(info);
	_Notify(event, events);
	return B_OK;
}


void
EventQueue::_Notify(select_event* event, uint16 events)
{
	if ((events & event->selected_events) == 0)
		return;

	const int32 previousEvents = atomic_or(&event->events, (events & ~B_EVENT_INVALID));

	// If the event is already being deleted, we should ignore this notification.
	if ((previousEvents & B_EVENT_DELETING) != 0)
		return;

	// If the event is already queued, and it is not becoming invalid,
	// we don't need to do anything more.
	if ((previousEvents & B_EVENT_QUEUED) != 0 && (events & B_EVENT_INVALID) == 0)
		return;

	InterruptsSpinLocker locker(fEventsLock);

	// We need to recheck B_EVENT_DELETING now we have the lock.
	if ((event->events & B_EVENT_DELETING) != 0)
		return;

	// If we get B_EVENT_INVALID it means the object we were monitoring was
	// deleted. The object's ID may now be reused, so we must remove it
	// from the event tree.
	if ((events & B_EVENT_INVALID) != 0) {
		atomic_or(&event->events, B_EVENT_INVALID);
		fEventTree.Remove(event);
	}

	// If it's not already queued, it's our responsibility to queue it.
	if ((atomic_or(&event->events, B_EVENT_QUEUED) & B_EVENT_QUEUED) == 0) {
		fEventList.Add(event);
		fQueueCondition.NotifyAll();
	}
}


ssize_t
EventQueue::Wait(event_wait_info* infos, int numInfos,
	int32 flags, bigtime_t timeout)
{
	ASSERT((flags & B_ABSOLUTE_TIMEOUT) != 0
		|| (timeout == B_INFINITE_TIMEOUT || timeout == 0));

	MutexLocker locker(&fLock);

	ssize_t count = 0;
	while (timeout == 0 || (system_time() < timeout)) {
		while (fEventList.IsEmpty() && !fClosing) {
			ConditionVariableEntry entry;
			fQueueCondition.Add(&entry);

			// We checked fEventList above without the lock, but we're in
			// the critical section here, so we must check it with a lock.
			InterruptsSpinLocker eventsLocker(fEventsLock);
			if (!fEventList.IsEmpty())
				break;
			eventsLocker.Unlock();

			locker.Unlock();
			status_t status = entry.Wait(flags | B_CAN_INTERRUPT, timeout);
			locker.Lock();
			if (status != B_OK)
				return status;
		}

		if (fClosing)
			return B_FILE_ERROR;
		if (numInfos == 0)
			return B_OK;

		count = _DequeueEvents(infos, numInfos);
		if (count != 0)
			break;

		// Due to level-triggered events, it is possible for the event list to have
		// been not empty and _DequeueEvents() still returns nothing. Hence, we loop.
	}

	return count;
}


ssize_t
EventQueue::_DequeueEvents(event_wait_info* infos, int numInfos)
{
	ASSERT_LOCKED_MUTEX(&fLock);

	ssize_t count = 0;

	const int32 kMaxToDeselect = 8;
	select_event* deselect[kMaxToDeselect];
	int32 deselectCount = 0;

	InterruptsSpinLocker eventsLocker(fEventsLock);

	// Add a marker element, so we don't loop forever after unlocking the list.
	// (There is only one invocation of _DequeueEvents() at a time.)
	select_event marker = {};
	fEventList.Add(&marker);

	for (select_event* event = NULL; count < numInfos; ) {
		if (!eventsLocker.IsLocked())
			eventsLocker.Lock();

		if (fEventList.Head() == NULL || fEventList.Head() == &marker)
			break;

		event = fEventList.RemoveHead();
		int32 events = atomic_and(&event->events,
			~(event->selected_events | B_EVENT_QUEUED));
		eventsLocker.Unlock();

		if ((events & B_EVENT_INVALID) == 0
				&& (event->behavior & B_EVENT_LEVEL_TRIGGERED) != 0) {
			// This event is level-triggered. We need to deselect and reselect it,
			// as its state may have changed since we were notified.
			const select_event tmp = *event;

			status_t status = _DeselectLocked(tmp.object, tmp.type);
			if (status == B_OK) {
				event = NULL;
				int32 tmpEvents = tmp.selected_events | tmp.behavior;
				status = _SelectLocked(tmp.object, tmp.type, &tmpEvents, tmp.user_data);
			}

			if (status == B_OK) {
				// Is the event still queued?
				event = _GetEventLocked(tmp.object, tmp.type);
				ASSERT(event != NULL);

				eventsLocker.Lock();
				events = atomic_and(&event->events,
					~(event->selected_events | B_EVENT_QUEUED));
				if ((events & B_EVENT_QUEUED) == 0) {
					// In case we raced with _Notify, put back whatever bits we did get.
					atomic_or(&event->events, events);
					continue;
				}
				fEventList.Remove(event);
				eventsLocker.Unlock();
			} else if (event == NULL) {
				// TODO: Object must've become invalid before we re-selected.
				// We should report that as B_EVENT_INVALID.
				continue;
			}
		}

		infos[count].object = event->object;
		infos[count].type = event->type;
		infos[count].user_data = event->user_data;
		infos[count].events = USER_EVENTS(events);
		count++;

		// All logic past this point has to do with deleting events.
		if ((events & B_EVENT_INVALID) == 0 && (event->behavior & B_EVENT_ONE_SHOT) == 0)
			continue;

		eventsLocker.Lock();

		// Check if the event was requeued.
		if ((atomic_and(&event->events, ~B_EVENT_QUEUED) & B_EVENT_QUEUED) != 0)
			fEventList.Remove(event);

		if ((events & B_EVENT_INVALID) != 0) {
			// The event will already have been removed from the tree.
			eventsLocker.Unlock();
			delete event;
		} else if ((event->behavior & B_EVENT_ONE_SHOT) != 0) {
			// We already checked B_EVENT_INVALID above, so we don't need to again.
			fEventTree.Remove(event);
			atomic_set(&event->events, B_EVENT_DELETING);

			deselect[deselectCount++] = event;
			if (deselectCount == kMaxToDeselect)
				break;
		}
	}

	if (!eventsLocker.IsLocked())
		eventsLocker.Lock();
	fEventList.Remove(&marker);
	eventsLocker.Unlock();

	if (deselectCount != 0) {
		for (int32 i = 0; i < deselectCount; i++) {
			select_event* event = deselect[i];

			_DeselectEvent(event);
			delete event;
		}

		// We don't need to notify waiters here.
	}

	return count;
}


select_event*
EventQueue::_GetEventLocked(int32 object, uint16 type)
{
	ASSERT_LOCKED_MUTEX(&fLock);

	InterruptsSpinLocker eventsLocker(fEventsLock);

	EventQueueTreeDefinition::Key key = { object, type };
	select_event* event = fEventTree.Find(key);
	if (event == NULL)
		return NULL;

	ASSERT((event->events & B_EVENT_DELETING) == 0);
	return event;
}


//	#pragma mark -- File descriptor ops



static status_t
event_queue_close(file_descriptor* descriptor)
{
	EventQueue* queue = (EventQueue*)descriptor->cookie;
	queue->Closed();
	return B_OK;
}


static void
event_queue_free(file_descriptor* descriptor)
{
	EventQueue* queue = (EventQueue*)descriptor->cookie;
	put_select_sync(queue);
}


#define GET_QUEUE_FD_OR_RETURN(fd, kernel, descriptor)	\
	do {												\
		status_t getError = get_queue_descriptor(fd, kernel, descriptor); \
		if (getError != B_OK)							\
			return getError;							\
	} while (false)


static struct fd_ops sEventQueueFDOps = {
	&event_queue_close,
	&event_queue_free
};


static status_t
get_queue_descriptor(int fd, bool kernel, file_descriptor*& descriptor)
{
	if (fd < 0)
		return B_FILE_ERROR;

	descriptor = get_fd(get_current_io_context(kernel), fd);
	if (descriptor == NULL)
		return B_FILE_ERROR;

	if (descriptor->ops != &sEventQueueFDOps) {
		put_fd(descriptor);
		return B_BAD_VALUE;
	}

	return B_OK;
}


//	#pragma mark - User syscalls


int
_user_event_queue_create(int openFlags)
{
	EventQueue* queue = new(std::nothrow) EventQueue(false);
	if (queue == NULL)
		return B_NO_MEMORY;

	ObjectDeleter<EventQueue> deleter(queue);

	file_descriptor* descriptor = alloc_fd();
	if (descriptor == NULL)
		return B_NO_MEMORY;

	descriptor->ops = &sEventQueueFDOps;
	descriptor->cookie = (struct event_queue*)queue;
	descriptor->open_mode = O_RDWR | openFlags;

	io_context* context = get_current_io_context(false);
	rw_lock_write_lock(&context->lock);
	int fd = new_fd(context, descriptor);
	if (fd < 0) {
		rw_lock_write_unlock(&context->lock);
		descriptor->ops = NULL;
		put_fd(descriptor);
		return fd;
	}

	fd_set_close_on_exec(context, fd, (openFlags & O_CLOEXEC) != 0);
	fd_set_close_on_fork(context, fd, (openFlags & O_CLOFORK) != 0);
	rw_lock_write_unlock(&context->lock);

	deleter.Detach();
	return fd;
}


status_t
_user_event_queue_select(int queue, event_wait_info* userInfos, int numInfos)
{
	if (numInfos <= 0)
		return B_BAD_VALUE;
	if (userInfos == NULL || !IS_USER_ADDRESS(userInfos))
		return B_BAD_ADDRESS;

	BStackOrHeapArray<event_wait_info, 16> infos(numInfos);
	if (!infos.IsValid())
		return B_NO_MEMORY;

	file_descriptor* descriptor;
	GET_QUEUE_FD_OR_RETURN(queue, false, descriptor);
	FileDescriptorPutter _(descriptor);

	EventQueue* eventQueue = (EventQueue*)descriptor->cookie;

	if (user_memcpy(infos, userInfos, sizeof(event_wait_info) * numInfos) != B_OK)
		return B_BAD_ADDRESS;

	status_t result = B_OK;

	for (int i = 0; i < numInfos; i++) {
		status_t error;
		if (infos[i].events > 0) {
			error = eventQueue->Select(infos[i].object, infos[i].type,
				&infos[i].events, infos[i].user_data);
		} else if (infos[i].events < 0) {
			uint32 selectedEvents = 0;
			error = eventQueue->Query(infos[i].object, infos[i].type,
				&selectedEvents, &infos[i].user_data);
			if (error == B_OK)
				infos[i].events = selectedEvents;
		} else /* == 0 */ {
			error = eventQueue->Deselect(infos[i].object, infos[i].type);
		}

		if (error != B_OK) {
			infos[i].events = error;
			result = B_ERROR;
		}
	}

	if (user_memcpy(userInfos, infos, sizeof(event_wait_info) * numInfos) != B_OK)
		return B_BAD_ADDRESS;

	return result;
}


ssize_t
_user_event_queue_wait(int queue, event_wait_info* userInfos, int numInfos,
	uint32 flags, bigtime_t timeout)
{
	syscall_restart_handle_timeout_pre(flags, timeout);

	if (numInfos < 0)
		return B_BAD_VALUE;
	if (numInfos > 0 && (userInfos == NULL || !IS_USER_ADDRESS(userInfos)))
		return B_BAD_ADDRESS;

	if ((flags & (B_RELATIVE_TIMEOUT | B_ABSOLUTE_TIMEOUT)) == 0)
		timeout = B_INFINITE_TIMEOUT;

	BStackOrHeapArray<event_wait_info, 16> infos(numInfos);
	if (!infos.IsValid())
		return B_NO_MEMORY;

	file_descriptor* descriptor;
	GET_QUEUE_FD_OR_RETURN(queue, false, descriptor);
	FileDescriptorPutter _(descriptor);

	EventQueue* eventQueue = (EventQueue*)descriptor->cookie;

	ssize_t result = eventQueue->Wait(infos, numInfos, flags, timeout);
	if (result < 0)
		return syscall_restart_handle_timeout_post(result, timeout);

	status_t status = B_OK;
	if (numInfos != 0)
		status = user_memcpy(userInfos, infos, sizeof(event_wait_info) * numInfos);

	return status == B_OK ? result : status;
}
