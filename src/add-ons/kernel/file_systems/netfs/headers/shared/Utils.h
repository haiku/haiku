// Utils.h

#ifndef UTILS_H
#define UTILS_H


#include <sys/socket.h>
#include <unistd.h>

#include <SupportDefs.h>

#include "Compatibility.h"

template<typename T> T max(const T& a, const T& b) { return (a > b ? a : b); }
template<typename T> T min(const T& a, const T& b) { return (a < b ? a : b); }

// safe_closesocket
/*!	There seems to be race condition on a net_server system, if two threads
	try to close the same socket at the same time. This is work-around. The
	variable which stores the socket ID must be a vint32.
*/
static inline
void
safe_closesocket(int32& socketVar)
{
	int32 socket = atomic_or(&socketVar, -1);
	close(socket);
}

#endif	// UTILS_H
