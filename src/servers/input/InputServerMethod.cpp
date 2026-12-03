/*
 * Copyright 2002-2026, Haiku, Inc. All rights reserved.
 * Distributed under the terms of the MIT License.
 */

#include <InputServerMethod.h>

#include <Autolock.h>
#include <Menu.h>
#include <Messenger.h>

#include "InputServer.h"
#include "InputServerTypes.h"

#include "remote_icon.h"


static int32 sNextMethodCookie = 1;


BInputServerMethod::BInputServerMethod(const char *name, const uchar *icon)
{
	CALLED();
	fOwner = new _BMethodAddOn_(this, name, icon);
}


BInputServerMethod::~BInputServerMethod()
{
	CALLED();
	delete fOwner;
}


status_t
BInputServerMethod::MethodActivated(bool active)
{
    return B_OK;
}


status_t
BInputServerMethod::EnqueueMessage(BMessage *message)
{
	return ((InputServer*)be_app)->EnqueueMethodMessage(message);
}


status_t
BInputServerMethod::SetName(const char *name)
{
    return fOwner->SetName(name);
}


status_t
BInputServerMethod::SetIcon(const uchar *icon)
{
    return fOwner->SetIcon(icon);
}


status_t
BInputServerMethod::SetMenu(const BMenu *menu, const BMessenger target)
{
    return fOwner->SetMenu(menu, target);
}


void BInputServerMethod::_ReservedInputServerMethod1() {}
void BInputServerMethod::_ReservedInputServerMethod2() {}
void BInputServerMethod::_ReservedInputServerMethod3() {}
void BInputServerMethod::_ReservedInputServerMethod4() {}


// #pragma mark - _BMethodAddOn_


_BMethodAddOn_::_BMethodAddOn_(BInputServerMethod *method, const char *name,
		const uchar *icon)
	:
	BLocker("_BMethodAddOn_"),
	fMethod(method),
	fMenu(NULL),
	fCookie(atomic_add(&sNextMethodCookie, 1))
{
	fName = name;
	if (icon != NULL)
		memcpy(fIcon, icon, 16*16*1);
	else
		memset(fIcon, 0x1d, 16*16*1);
}


_BMethodAddOn_::~_BMethodAddOn_()
{
	delete fMenu;
}


status_t
_BMethodAddOn_::SetName(const char* name)
{
	CALLED();
	BAutolock _(this);

	fName = name;

	BMessage msg(IS_UPDATE_NAME);
	msg.AddInt32("cookie", fCookie);
	msg.AddString("name", name);
	if (((InputServer*)be_app)->MethodReplicant())
		return ((InputServer*)be_app)->MethodReplicant()->SendMessage(&msg);
	else
		return B_ERROR;
}


status_t
_BMethodAddOn_::SetIcon(const uchar* icon)
{	
	CALLED();
	BAutolock _(this);

	if (icon != NULL)
		memcpy(fIcon, icon, 16*16*1);
	else
		memset(fIcon, 0x1d, 16*16*1);

	BMessage msg(IS_UPDATE_ICON);
	msg.AddInt32("cookie", fCookie);
	msg.AddData("icon", B_RAW_TYPE, icon, 16*16*1);
	if (((InputServer*)be_app)->MethodReplicant())
		return ((InputServer*)be_app)->MethodReplicant()->SendMessage(&msg);
	else
		return B_ERROR;
}


status_t
_BMethodAddOn_::SetMenu(const BMenu *menu, const BMessenger &messenger)
{
	CALLED();
	BAutolock _(this);

	fMenu = menu;
	fMessenger = messenger;

	BMessage msg(IS_UPDATE_MENU);
	msg.AddInt32("cookie", fCookie);
	BMessage menuMsg;
	if (menu)
		menu->Archive(&menuMsg);
	msg.AddMessage("menu", &menuMsg);
	msg.AddMessenger("target", messenger);
	if (((InputServer*)be_app)->MethodReplicant())
		return ((InputServer*)be_app)->MethodReplicant()->SendMessage(&msg);
	else
		return B_ERROR;
}


status_t
_BMethodAddOn_::MethodActivated(bool activate)
{
	CALLED();

	if (fMethod == NULL)
		return B_ERROR;

	PRINT(("%s cookie %" B_PRId32 "\n", __PRETTY_FUNCTION__, fCookie));
	if (activate && ((InputServer*)be_app)->MethodReplicant()) {
		BMessage msg(IS_UPDATE_METHOD);
			msg.AddInt32("cookie", fCookie);
				((InputServer*)be_app)->MethodReplicant()->SendMessage(&msg);
	}
	return fMethod->MethodActivated(activate);
}


status_t
_BMethodAddOn_::AddMethod()
{
	PRINT(("%s cookie %" B_PRId32 "\n", __PRETTY_FUNCTION__, fCookie));
	BAutolock _(this);

	BMessage msg(IS_ADD_METHOD);
	msg.AddInt32("cookie", fCookie);
	msg.AddString("name", fName);
	msg.AddData("icon", B_RAW_TYPE, fIcon, 16*16*1);
	BMessage menuMsg;
	if (fMenu != NULL)
		fMenu->Archive(&menuMsg);
	msg.AddMessage("menu", &menuMsg);
	msg.AddMessenger("target", fMessenger);
	if (((InputServer*)be_app)->MethodReplicant())
		return ((InputServer*)be_app)->MethodReplicant()->SendMessage(&msg);
	else
		return B_ERROR;
}


// #pragma mark - KeymapMethod


KeymapMethod::KeymapMethod()
	:
	BInputServerMethod("Roman", kRemoteBits)
{
}


KeymapMethod::~KeymapMethod()
{
}
