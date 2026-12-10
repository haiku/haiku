/*
 * Copyright 2003-2013 Haiku, Inc. All Rights Reserved.
 * Distributed under the terms of the MIT License.
 *
 * Authors:
 *		Jérôme Duval, jerome.duval@free.fr
 *		Julun, host.haiku@gmx.de
 *		Michael Phipps
 *		John Scipione, jscipione@gmail.com
 */


#include "PasswordWindow.h"

#include <Alert.h>
#include <Box.h>
#include <Button.h>
#include <Catalog.h>
#include <ControlLook.h>
#include <LayoutBuilder.h>
#include <LayoutItem.h>
#include <RadioButton.h>
#include <Screen.h>
#include <Size.h>
#include <TextControl.h>

#include <ctype.h>

#include "ScreenSaverSettings.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "ScreenSaver"


static const uint32 kPasswordTextWidth = 12;
static const char* kEyeSymbol = "\xf0\x9f\x91\x81";

static const uint32 kMsgDone = 'done';
static const uint32 kMsgPasswordTypeChanged = 'pwtp';
static const uint32 kMsgShowPassword = 'pwsh';


PasswordWindow::PasswordWindow(ScreenSaverSettings& settings)
	:
	BWindow(BRect(100, 100, 300, 200), B_TRANSLATE("Password Window"),
		B_MODAL_WINDOW_LOOK, B_MODAL_APP_WINDOW_FEEL, B_NOT_RESIZABLE
			| B_ASYNCHRONOUS_CONTROLS | B_AUTO_UPDATE_SIZE_LIMITS),
	fSettings(settings)
{
	_Setup();
	Update();
}


void
PasswordWindow::_Setup()
{
	float spacing = be_control_look->DefaultItemSpacing();

	BView* topView = new BView("topView", B_WILL_DRAW);
	topView->SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
	topView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));

	BBox* systemBox = new BBox("systemBox");
	systemBox->SetBorder(B_NO_BORDER);

	fUseSystem = new BRadioButton("useSystem",
		B_TRANSLATE("Use system password"),
		new BMessage(kMsgPasswordTypeChanged));
	systemBox->SetLabel(fUseSystem);

	BBox* customBox = new BBox("customBox");

	fUseCustom = new BRadioButton("useCustom",
		B_TRANSLATE("Use custom password"),
		new BMessage(kMsgPasswordTypeChanged));
	customBox->SetLabel(fUseCustom);

	fPasswordControl = new BTextControl("passwordTextView",
		B_TRANSLATE("Password:"), B_EMPTY_STRING, NULL);
	fPasswordControl->TextView()->HideTyping(true);
	fPasswordControl->SetAlignment(B_ALIGN_RIGHT, B_ALIGN_LEFT);

	BLayoutItem* passwordTextView
		= fPasswordControl->CreateTextViewLayoutItem();
	passwordTextView->SetExplicitMinSize(BSize(spacing * kPasswordTextWidth,
		B_SIZE_UNSET));

	fConfirmControl = new BTextControl("confirmTextView",
		B_TRANSLATE("Confirm password:"), B_EMPTY_STRING, NULL);
	fConfirmControl->SetExplicitMinSize(BSize(spacing * kPasswordTextWidth,
		B_SIZE_UNSET));
	fConfirmControl->TextView()->HideTyping(true);
	fConfirmControl->SetAlignment(B_ALIGN_RIGHT, B_ALIGN_LEFT);

	BLayoutItem* confirmTextView = fConfirmControl->CreateTextViewLayoutItem();
	confirmTextView->SetExplicitMinSize(BSize(spacing * kPasswordTextWidth,
		B_SIZE_UNSET));

	fShowPasswordButton = new BButton(kEyeSymbol, new BMessage(kMsgShowPassword));
	fShowPasswordButton->SetToolTip(B_TRANSLATE("Show password"));
	fShowPasswordButton->SetBehavior(BButton::B_TOGGLE_BEHAVIOR);
	float width = fShowPasswordButton->PreferredSize().Height();
	fShowPasswordButton->SetExplicitSize(BSize(width, B_SIZE_UNSET));

	customBox->AddChild(BLayoutBuilder::Group<>(B_VERTICAL)
		.SetInsets(B_USE_SMALL_SPACING)
		.AddGrid(B_USE_DEFAULT_SPACING, B_USE_SMALL_SPACING)
			.Add(fPasswordControl->CreateLabelLayoutItem(), 0, 0)
			.Add(passwordTextView, 1, 0)
			.Add(fConfirmControl->CreateLabelLayoutItem(), 0, 1)
			.Add(confirmTextView, 1, 1)
			.Add(fShowPasswordButton, 2, 0, 1, 2)
			.End()
		.View());

	BButton* doneButton = new BButton("done", B_TRANSLATE("Done"),
		new BMessage(kMsgDone));

	BButton* cancelButton = new BButton("cancel", B_TRANSLATE("Cancel"),
		new BMessage(B_CANCEL));

	BLayoutBuilder::Group<>(topView, B_VERTICAL, 0)
		.SetInsets(B_USE_DEFAULT_SPACING)
		.Add(systemBox)
		.Add(customBox)
		.AddStrut(B_USE_DEFAULT_SPACING)
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(cancelButton)
			.Add(doneButton)
			.End()
		.End();

	doneButton->MakeDefault(true);

	SetLayout(new BGroupLayout(B_VERTICAL));
	GetLayout()->AddView(topView);
}


void
PasswordWindow::Update()
{
	if (fSettings.UseSystemPassword())
		fUseSystem->SetValue(B_CONTROL_ON);
	else {
		fUseCustom->SetValue(B_CONTROL_ON);
		fPasswordControl->MakeFocus(true);
	}

	bool useSysPassword = (fUseCustom->Value() > 0);
	fConfirmControl->SetEnabled(useSysPassword);
	fPasswordControl->SetEnabled(useSysPassword);
	fShowPasswordButton->SetEnabled(useSysPassword);
}


void
PasswordWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgDone:
			fSettings.SetLockMethod(fUseCustom->Value() ? "custom" : "system");
			if (fUseCustom->Value()) {
				if (strcmp(fPasswordControl->Text(), fConfirmControl->Text())
						!= 0) {
					BAlert* alert = new BAlert("noMatch",
						B_TRANSLATE("Passwords don't match. Please try again."),
						B_TRANSLATE("OK"));
					alert->SetFlags(alert->Flags() | B_CLOSE_ON_ESCAPE);
					alert->Go();
					break;
				}
				fSettings.SetPassword(crypt(fPasswordControl->Text(), NULL));
			} else
				fSettings.SetPassword("");

			fPasswordControl->SetText("");
			fConfirmControl->SetText("");
			fSettings.Save();
			Hide();
			break;

		case B_CANCEL:
			fPasswordControl->SetText("");
			fConfirmControl->SetText("");
			Hide();
			break;

		case kMsgPasswordTypeChanged:
			fSettings.SetLockMethod(fUseCustom->Value() > 0 ? "custom" : "system");
			Update();
			break;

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

			temp = fConfirmControl->Text();
			fConfirmControl->TextView()->GetSelection(&start, &end);
			fConfirmControl->TextView()->HideTyping(state);
			fConfirmControl->SetText(temp);
			fConfirmControl->TextView()->Select(start, end);

			fShowPasswordButton->SetToolTip(
				state ? B_TRANSLATE("Show password") : B_TRANSLATE("Hide password"));
			break;
		}
		default:
			BWindow::MessageReceived(message);
	}
}
