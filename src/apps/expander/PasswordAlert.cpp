/*
 * Copyright 2003-2026 Haiku, Inc. All rights reserved.
 * Distributed under the terms of the MIT License.
 *
 * Authors:
 *		Jérôme Duval
 *		Philippe Houdoin
 */

#include "PasswordAlert.h"

#include <Application.h>
#include <Bitmap.h>
#include <Button.h>
#include <Catalog.h>
#include <ControlLook.h>
#include <Entry.h>
#include <IconUtils.h>
#include <LayoutBuilder.h>
#include <Message.h>
#include <Path.h>
#include <Resources.h>
#include <Screen.h>
#include <StringView.h>
#include <TextControl.h>
#include <TextView.h>
#include <View.h>

#include "StripeView.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "PasswordAlert"


static const int kSemTimeOut = 50000;

static const int kWindowMinWidth = 310;

static const char* kEyeSymbol = "\xf0\x9f\x91\x81";
static const uint32 kMsgShowPassword = 'pwsh';


PasswordAlert::PasswordAlert(const char* title, const char* fileName)
	:
	BWindow(BRect(0, 0, 100, 100), title, B_MODAL_WINDOW,
		B_NOT_CLOSABLE | B_NOT_RESIZABLE | B_ASYNCHRONOUS_CONTROLS),
	fIcon(_IconSize(), B_RGBA32),
	fPasswordControl(NULL),
	fSemaphore(-1)
{
	BIconUtils::GetSystemIcon("dialog-warning", &fIcon);

	// Load locker vector icon data from app ressources
	BResources* resources = be_app->AppResources();
	if (resources != NULL) {
		size_t dataSize;
		const uint8* data
			= (const uint8*)resources->LoadResource(B_VECTOR_ICON_TYPE, "locker-closed", &dataSize);
		if (data != NULL && dataSize > 0)
			BIconUtils::GetVectorIcon((const uint8*)data, dataSize, &fIcon);
	}

	BStripeView* stripeView = new BStripeView(fIcon);

	fPasswordControl = new BTextControl("_password_", "", NULL, new BMessage('pass'));
	fPasswordControl->TextView()->HideTyping(true);

	fShowPasswordButton = new BButton(kEyeSymbol, new BMessage(kMsgShowPassword));
	fShowPasswordButton->SetToolTip(B_TRANSLATE("Show password"));
	fShowPasswordButton->SetBehavior(BButton::B_TOGGLE_BEHAVIOR);
	const float height = fPasswordControl->Bounds().Height();
	fShowPasswordButton->SetExplicitSize(BSize(height, height));

	BButton* cancelButton = new BButton(B_TRANSLATE("Cancel"), new BMessage('cncl'));
	BButton* okButton = new BButton(B_TRANSLATE("OK"), new BMessage('pass'));

	BTextView* textView = new BTextView("_password_text_");
	textView->SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
	rgb_color textColor = ui_color(B_PANEL_TEXT_COLOR);
	textView->SetFontAndColor(be_plain_font, B_FONT_ALL, &textColor);
	textView->MakeEditable(false);
	textView->MakeSelectable(false);
	textView->SetWordWrap(true);
	textView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));

	BEntry entry(fileName, true);
	BPath filePath(&entry);
	BString text;
	text << B_TRANSLATE(
		"'%filename%' appears to be protected.\n"
		"Please enter its password:"
	);
	text.ReplaceAll("%filename%", filePath.Leaf());
	textView->SetText(text);

	BLayoutBuilder::Group<>(this, B_HORIZONTAL, 0)
		.Add(stripeView)
		.AddGroup(B_VERTICAL, B_USE_HALF_ITEM_SPACING)
			.SetInsets(B_USE_DEFAULT_SPACING)
			.Add(textView)
			.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
				.Add(fPasswordControl)
				.Add(fShowPasswordButton)
				.End()
			.AddStrut(B_USE_DEFAULT_SPACING)
			.AddGroup(B_HORIZONTAL, B_USE_HALF_ITEM_SPACING)
				.AddGlue()
				.Add(cancelButton)
				.Add(okButton);

	fPasswordControl->MakeFocus();
	SetDefaultButton(okButton);

	float fontFactor = be_plain_font->Size() / 11.0f;
	GetLayout()->SetExplicitMinSize(BSize(kWindowMinWidth * fontFactor, B_SIZE_UNSET));

	ResizeToPreferred();

	// Return early if we've already been moved...
	if (Frame().left != 0 && Frame().right != 0)
		return;

	// otherwise center ourselves on-top of parent window/screen
	BWindow* parent = dynamic_cast<BWindow*>(BLooper::LooperForThread(find_thread(NULL)));
	const BRect frame = parent != NULL ? parent->Frame() : BScreen(this).Frame();

	CenterIn(frame);
}


status_t
PasswordAlert::Go(BString& password)
{
	fSemaphore = create_sem(0, "PasswordAlertSem");
	if (fSemaphore < B_OK) {
		Quit();
		return B_NO_MEMORY;
	}

	fStatus = B_CANCEL;

	// Get the originating window, if it exists
	BWindow* window
		= dynamic_cast<BWindow*>(BLooper::LooperForThread(find_thread(NULL)));

	Show();

	// Heavily modified from TextEntryAlert code; the original didn't let the
	// blocked window ever draw.
	if (window != NULL) {
		status_t status;
		for (;;) {
			do {
				status = acquire_sem_etc(fSemaphore, 1, B_RELATIVE_TIMEOUT, kSemTimeOut);
				// We've (probably) had our time slice taken away from us
			} while (status == B_INTERRUPTED);

			if (status == B_BAD_SEM_ID) {
				// Semaphore was finally nuked in MessageReceived
				break;
			}
			window->UpdateIfNeeded();
		}
	} else {
		// No window to update, so just hang out until we're done.
		while (acquire_sem(fSemaphore) == B_INTERRUPTED) {
			;
		}
	}

	if (fStatus == B_OK)
		password = fPasswordControl->Text();

	if (Lock())
		Quit();

	return fStatus;
}


void
PasswordAlert::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case 'cncl':
		case 'pass':
		{
			fStatus = message->what == 'cncl' ? B_CANCEL : B_OK;
			delete_sem(fSemaphore);
			fSemaphore = -1;
			break;
		}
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

			fShowPasswordButton->SetToolTip(
				state ? B_TRANSLATE("Show password") : B_TRANSLATE("Hide password"));
			break;
		}
		default:
			return BWindow::MessageReceived(message);
	}
}


BRect
PasswordAlert::_IconSize()
{
	return BRect(BPoint(0, 0), be_control_look->ComposeIconSize(32));
}
