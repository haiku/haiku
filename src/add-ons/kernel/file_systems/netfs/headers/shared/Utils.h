// Utils.h

#ifndef UTILS_H
#define UTILS_H


#include <sys/socket.h>
#include <unistd.h>

#include <SupportDefs.h>

#include "Compatibility.h"

template<typename T> T max(const T& a, const T& b) { return (a > b ? a : b); }
template<typename T> T min(const T& a, const T& b) { return (a < b ? a : b); }

#endif	// UTILS_H
