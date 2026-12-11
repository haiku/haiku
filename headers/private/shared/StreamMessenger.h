/*
 * Copyright 2011-2016, Haiku, Inc. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef STREAM_MESSENGER_H
#define STREAM_MESSENGER_H

#include <OS.h>
#include <DataIO.h>


class BMessage;
class BMessenger;


namespace BPrivate {

class BStreamMessenger {
public:
								BStreamMessenger();
								BStreamMessenger(BDataIO* stream);
	virtual						~BStreamMessenger();

			void				Unset();
			status_t			SetTo(BDataIO* stream);

			status_t			InitCheck() const { return fInitStatus; }

	virtual	status_t			SendMessage(const BMessage& message);
	virtual	status_t			SendMessage(const BMessage& message,
									BMessage& _reply,
									bigtime_t timeout = B_INFINITE_TIMEOUT);
	virtual	status_t			SendMessage(const BMessage& message,
									BMessenger& replyTarget,
									bigtime_t timeout = B_INFINITE_TIMEOUT);
	virtual	status_t			SendReply(const BMessage& message,
									const BMessage& reply);

								// wait for unsolicited message on socket
	virtual	status_t			ReceiveMessage(BMessage& _message,
									bigtime_t timeout = B_INFINITE_TIMEOUT);

private:
			struct Private;

private:
								BStreamMessenger(const BStreamMessenger&);
			BStreamMessenger&	operator=(const BStreamMessenger&);

			void				_Init();
			status_t			_WaitForMessage(bigtime_t timeout);
			status_t			_SendMessage(const BMessage& message);
			status_t			_ReadMessage(BMessage& _message);
			status_t			_ReadReply(int64 replyID,
									BMessage& _reply, bigtime_t timeout);

	static	status_t			_MessageReader(void* arg);

private:
			Private*			fPrivateData;
			BDataIO*			fStream;
			status_t			fInitStatus;
};

} // namespace BPrivate

using BPrivate::BStreamMessenger;


#endif	// STREAM_MESSENGER_H
