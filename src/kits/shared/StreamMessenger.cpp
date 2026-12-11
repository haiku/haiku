/*
 * Copyright 2009-2011, Axel Dörfler, axeld@pinc-software.de.
 * Copyright 2016, Rene Gollent, rene@gollent.com.
 * Copyringt 2026, Haiku, Inc. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include <StreamMessenger.h>

#include <Message.h>
#include <MessageQueue.h>
#include <Messenger.h>

#include <AutoDeleter.h>
#include <AutoLocker.h>
#include <HashMap.h>
#include <StackOrHeapArray.h>


static const char* kReplySenderIDField = "socket_messenger:sender_reply_id";
static const char* kReplyReceiverIDField = "socket_messenger:reply_id";


// #pragma mark - BStreamMessenger::Private


struct BStreamMessenger::Private {
			typedef SynchronizedHashMap<HashKey64<int64>,
									BMessage> ReplyMessageMap;

								Private();
	virtual						~Private();

			void				ClearMessages();

			bool				fRunning;
			sem_id				fMessageWaiters;
			thread_id			fReplyReader;
			ReplyMessageMap		fReceivedReplies;
			BMessageQueue		fReceivedMessages;
			int64				fReplyIDCounter;
};


BStreamMessenger::Private::Private()
	:
	fRunning(false),
	fMessageWaiters(-1),
	fReplyReader(-1),
	fReceivedReplies(),
	fReceivedMessages(),
	fReplyIDCounter(0)
{
}


BStreamMessenger::Private::~Private()
{
	if (fMessageWaiters > 0)
		delete_sem(fMessageWaiters);
	if (fReplyReader > 0)
		wait_for_thread(fReplyReader, NULL);

	ClearMessages();
}


void
BStreamMessenger::Private::ClearMessages()
{
	fReceivedReplies.Clear();
	AutoLocker<BMessageQueue> queueLocker(fReceivedMessages);
	while (!fReceivedMessages.IsEmpty())
		delete fReceivedMessages.NextMessage();
}


// #pragma mark - BStreamMessenger


BStreamMessenger::BStreamMessenger()
	:
	fPrivateData(NULL),
	fStream(NULL),
	fInitStatus(B_NO_INIT)
{
	_Init();
}


BStreamMessenger::BStreamMessenger(BDataIO* stream)
	:
	fPrivateData(NULL),
	fStream(NULL),
	fInitStatus(B_NO_INIT)
{
	_Init();
	if (fPrivateData == NULL || stream == NULL)
		return;

	SetTo(stream);
}


BStreamMessenger::~BStreamMessenger()
{
	Unset();

	delete fPrivateData;
}


void
BStreamMessenger::Unset()
{
	if (fPrivateData == NULL)
		return;

	fPrivateData->fRunning = false;

	if (fPrivateData->fReplyReader >= 0) {
		send_signal(fPrivateData->fReplyReader, SIGCONT);
		wait_for_thread(fPrivateData->fReplyReader, NULL);
		fPrivateData->fReplyReader = -1;
	}
	fPrivateData->ClearMessages();

	fStream = NULL;

	release_sem_etc(fPrivateData->fMessageWaiters, 1, B_RELEASE_ALL);

	fInitStatus = B_NO_INIT;
}


status_t
BStreamMessenger::SetTo(BDataIO* stream)
{
	if (fStream != NULL)
		Unset();
	if (fInitStatus != B_NO_INIT)
		return fInitStatus;

	fStream = stream;
	if (fStream == NULL)
		return fInitStatus;

	fPrivateData->fRunning = true;

	fPrivateData->fReplyReader = spawn_thread(&_MessageReader,
		"Message Reader", B_NORMAL_PRIORITY, this);
	if (fPrivateData->fReplyReader < 0) {
		fInitStatus = fPrivateData->fReplyReader;
		fPrivateData->fReplyReader = -1;
		return fInitStatus;
	}

	fInitStatus = resume_thread(fPrivateData->fReplyReader);
	return fInitStatus;
}


status_t
BStreamMessenger::SendMessage(const BMessage& message)
{
	return _SendMessage(message);
}


status_t
BStreamMessenger::SendMessage(const BMessage& message, BMessage& _reply,
	bigtime_t timeout)
{
	int64 replyID = atomic_add64(&fPrivateData->fReplyIDCounter, 1);
	BMessage temp(message);
	temp.AddInt64(kReplySenderIDField, replyID);
	status_t error = _SendMessage(temp);
	if (error != B_OK)
		return error;

	return _ReadReply(replyID, _reply, timeout);
}


status_t
BStreamMessenger::SendMessage(const BMessage& message,
	BMessenger& replyTarget, bigtime_t timeout)
{
	BMessage reply;
	status_t error = SendMessage(message, reply, timeout);
	if (error != B_OK)
		return error;

	return replyTarget.SendMessage(&reply);
}


status_t
BStreamMessenger::SendReply(const BMessage& message, const BMessage& reply)
{
	int64 replyID;
	if (message.FindInt64(kReplySenderIDField, &replyID) != B_OK)
		return B_NOT_ALLOWED;

	BMessage replyMessage(reply);
	replyMessage.AddInt64(kReplyReceiverIDField, replyID);
	return SendMessage(replyMessage);
}


status_t
BStreamMessenger::ReceiveMessage(BMessage& _message, bigtime_t timeout)
{
	status_t error = B_OK;
	AutoLocker<BMessageQueue> queueLocker(fPrivateData->fReceivedMessages);
	for (;;) {
		if (!fPrivateData->fReceivedMessages.IsEmpty()) {
			BMessage* nextMessage
				= fPrivateData->fReceivedMessages.NextMessage();
			_message = *nextMessage;
			delete nextMessage;
			break;
		}

		queueLocker.Unlock();
		error = _WaitForMessage(timeout);
		if (error != B_OK)
			break;
		if (!fPrivateData->fRunning) {
			error = B_CANCELED;
			break;
		}
		queueLocker.Lock();
	}

	return error;
}


void
BStreamMessenger::_Init()
{
	if (fPrivateData != NULL)
		return;

	BStreamMessenger::Private* data
		= new(std::nothrow) BStreamMessenger::Private;

	if (data == NULL) {
		fInitStatus = B_NO_MEMORY;
		return;
	}

	data->fMessageWaiters = create_sem(0, "message waiters");
	if (data->fMessageWaiters < 0) {
		fInitStatus = data->fMessageWaiters;
		delete data;
		return;
	}

	fPrivateData = data;
}


status_t
BStreamMessenger::_WaitForMessage(bigtime_t timeout)
{
	bigtime_t absoluteTimeout = B_INFINITE_TIMEOUT;
	if (timeout >= 0 && timeout != absoluteTimeout)
		absoluteTimeout = system_time() + timeout;

	for (;;) {
		status_t error = acquire_sem_etc(fPrivateData->fMessageWaiters, 1,
			B_ABSOLUTE_TIMEOUT, absoluteTimeout);
		if (error == B_INTERRUPTED)
			continue;
		if (error != B_OK)
			return error;
		break;
	}

	return B_OK;
}


status_t
BStreamMessenger::_SendMessage(const BMessage& message)
{
	ssize_t flatSize = message.FlattenedSize();
	ssize_t totalSize = flatSize + sizeof(uint32);

	if (flatSize <= 0)
		return B_BAD_VALUE;
	if ((size_t)flatSize > UINT32_MAX)
		return EMSGSIZE;

	BStackOrHeapArray<char, 512> buffer(totalSize);
	if (!buffer.IsValid())
		return B_NO_MEMORY;

	*(uint32*)&*buffer = flatSize;
	char* messageBuffer = buffer + sizeof(uint32);
	status_t error = message.Flatten(messageBuffer, flatSize);
	if (error != B_OK)
		return error;

	return fStream->WriteExactly(buffer, totalSize);
}


status_t
BStreamMessenger::_ReadMessage(BMessage& _message)
{
	uint32 size = 0;
	ssize_t read = fStream->Read(&size, sizeof(size));
	if (read < 0)
		return read;
	if (read != sizeof(size)) {
		status_t status = fStream->ReadExactly(
			((uint8*)&size) + read, sizeof(size) - read);
		if (status != B_OK)
			return B_MISMATCHED_VALUES;
	}

	BStackOrHeapArray<char, 512> buffer(size);
	if (!buffer.IsValid())
		return B_NO_MEMORY;

	status_t status = fStream->ReadExactly(buffer, size);
	if (status != B_OK)
		return B_MISMATCHED_VALUES;

	return _message.Unflatten(buffer, size);
}


status_t
BStreamMessenger::_ReadReply(const int64 replyID, BMessage& reply,
	bigtime_t timeout)
{
	status_t error = B_OK;
	for (;;) {
		if (fPrivateData->fReceivedReplies.ContainsKey(replyID)) {
			reply = fPrivateData->fReceivedReplies.Remove(replyID);
			break;
		}

		error = _WaitForMessage(timeout);
		if (error != B_OK)
			break;
		if (!fPrivateData->fRunning) {
			error = B_CANCELED;
			break;
		}
	}

	return error;
}


status_t
BStreamMessenger::_MessageReader(void* arg)
{
	BStreamMessenger* messenger = (BStreamMessenger*)arg;
	BStreamMessenger::Private* data = messenger->fPrivateData;
	status_t error = B_OK;

	for (;;) {
		BMessage message;
		error = messenger->_ReadMessage(message);
		if (error == B_INTERRUPTED) {
			if (!data->fRunning)
				break;
			continue;
		}
		if (error != B_OK)
			break;

		int64 replyID;
		if (message.FindInt64(kReplyReceiverIDField, &replyID) == B_OK) {
			error = data->fReceivedReplies.Put(replyID, message);
			if (error != B_OK)
				break;
		} else {
			BMessage* queueMessage = new(std::nothrow) BMessage(message);
			if (queueMessage == NULL) {
				error = B_NO_MEMORY;
				break;
			}

			AutoLocker<BMessageQueue> queueLocker(
				data->fReceivedMessages);
			data->fReceivedMessages.AddMessage(queueMessage);
		}


		release_sem_etc(data->fMessageWaiters, 1, B_RELEASE_ALL);
	}

	// if we exit our message loop, ensure everybody wakes up and knows
	// we're no longer receiving messages.
	data->fRunning = false;
	release_sem_etc(data->fMessageWaiters, 1, B_RELEASE_ALL);
	return error;
}
