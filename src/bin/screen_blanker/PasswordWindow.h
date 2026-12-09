/*
 * Copyright 2003-2026, Haiku, Inc. All Rights Reserved.
 * Distributed under the terms of the MIT License.
 *
 * Authors:
 *		Michael Phipps
 *		Jérôme Duval, jerome.duval@free.fr
 *		Philippe Houdoin
 */

#ifndef PASSWORD_WINDOW_H
#define PASSWORD_WINDOW_H


#include <Bitmap.h>
#include <Rect.h>
#include <TextControl.h>
#include <Window.h>


const static int32 kMsgUnlock = 'ULMS';


class PasswordWindow : public BWindow {
public:
	PasswordWindow();

	const char*	Password() { return fPasswordControl->Text(); }
	void 		ClearPassword();

private:
	static BRect	_IconSize();

	BBitmap			fIcon;
	BTextControl*	fPasswordControl;
};


#endif // PASSWORDWINDOW_H
