/*
 * Copyright 2003-2026, Haiku, Inc. All rights reserved.
 * Distributed under the terms of the MIT License.
 *
 * Authors:
 *		Michael Phipps
 *		Jérôme Duval, jerome.duval@free.fr
 *		Julun <host.haiku@gmx.de>
 *		Philippe Houdoin
 */


#include "PasswordWindow.h"

#include <Application.h>
#include <Button.h>
#include <Catalog.h>
#include <ControlLook.h>
#include <File.h>
#include <IconUtils.h>
#include <LayoutBuilder.h>
#include <Resources.h>
#include <Roster.h>
#include <Screen.h>

#include <WindowPrivate.h>

#include "StripeView.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "Screensaver password dialog"


static const int kWindowMinWidth = 310;
static const char* kEyeSymbol = "\xf0\x9f\x91\x81";


PasswordWindow::PasswordWindow()
	:
	BWindow(BRect(0, 0, 300, 150), "Enter password", B_MODAL_WINDOW_LOOK, kPasswordWindowFeel,
		B_NOT_MOVABLE | B_NOT_CLOSABLE | B_NOT_ZOOMABLE | B_NOT_MINIMIZABLE
		| B_NOT_RESIZABLE | B_ASYNCHRONOUS_CONTROLS, B_ALL_WORKSPACES),
	fIcon(_IconSize(), B_RGBA32),
	fPasswordControl(NULL)
{
	// Load locker vector icon data from app ressources
	app_info info;
	be_app->GetAppInfo(&info);
	BFile file(&info.ref, B_READ_ONLY);

	BResources resources;
	if (resources.SetTo(&file) == B_OK) {
		size_t dataSize;
		const uint8* data
			= (const uint8*)resources.LoadResource(B_VECTOR_ICON_TYPE, "locker-closed", &dataSize);
		if (data != NULL && dataSize > 0)
			BIconUtils::GetVectorIcon((const uint8*)data, dataSize, &fIcon);
	} else
		BIconUtils::GetSystemIcon("dialog-warning", &fIcon);

	BStripeView* stripeView = new BStripeView(fIcon);

	fPasswordControl = new BTextControl("password", B_TRANSLATE("Enter password:"),
		"VeryLongPasswordPossible", NULL);
	fPasswordControl->SetAlignment(B_ALIGN_LEFT, B_ALIGN_LEFT);
	fPasswordControl->TextView()->HideTyping(true);

	fShowPasswordButton = new BButton(kEyeSymbol, new BMessage(kMsgShowPassword));
	fShowPasswordButton->SetBehavior(BButton::B_TOGGLE_BEHAVIOR);
	const float height = fPasswordControl->Bounds().Height();
	fShowPasswordButton->SetExplicitSize(BSize(height, height));

	BButton* unlockButton = new BButton("unlock", B_TRANSLATE("Unlock"), new BMessage(kMsgUnlock));
	unlockButton->SetTarget(NULL, be_app);

	BTextView* titleView = new BTextView("title");
	titleView->SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
	rgb_color textColor = ui_color(B_PANEL_TEXT_COLOR);
	titleView->SetFontAndColor(be_bold_font, B_FONT_ALL, &textColor);
	titleView->MakeEditable(false);
	titleView->MakeSelectable(false);
	titleView->SetWordWrap(true);
	titleView->SetText(B_TRANSLATE("Unlock screen saver"));
	titleView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));

	BLayoutBuilder::Group<>(this, B_HORIZONTAL, 0)
		.Add(stripeView)
		.AddGroup(B_VERTICAL, B_USE_HALF_ITEM_SPACING)
			.SetInsets(B_USE_HALF_ITEM_INSETS)
			.Add(titleView)
			.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
				.Add(fPasswordControl)
				.Add(fShowPasswordButton)
				.End()
			.AddStrut(B_USE_DEFAULT_SPACING)
			.AddGroup(B_HORIZONTAL, B_USE_HALF_ITEM_SPACING)
				.AddGlue()
				.Add(unlockButton);

	fPasswordControl->MakeFocus(true);
	SetDefaultButton(unlockButton);

	float fontFactor = be_plain_font->Size() / 11.0f;
	GetLayout()->SetExplicitMinSize(BSize(kWindowMinWidth * fontFactor, B_SIZE_UNSET));

	ResizeToPreferred();
	CenterOnScreen();
}


void
PasswordWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgShowPassword:
		{
			// HideTyping() will clear the text, so we save and restore it and caret position
			bool state = message->GetInt32("be:value", 1) == B_CONTROL_OFF;
			int32 start;
			int32 end;
			BString temp = fPasswordControl->Text();
			fPasswordControl->TextView()->GetSelection(&start, &end);
			fPasswordControl->TextView()->HideTyping(state);
			fPasswordControl->SetText(temp);
			fPasswordControl->TextView()->Select(start, end);
			break;
		}
		default:
			BWindow::MessageReceived(message);
	}
}


void
PasswordWindow::ClearPassword()
{
	if (Lock()) {
		fPasswordControl->SetText(B_EMPTY_STRING);
		fPasswordControl->MakeFocus(true);
		fPasswordControl->TextView()->HideTyping(true);
		fShowPasswordButton->SetValue(B_CONTROL_OFF);
		Unlock();
	}
}


BRect
PasswordWindow::_IconSize()
{
	return BRect(BPoint(0, 0), be_control_look->ComposeIconSize(32));
}
