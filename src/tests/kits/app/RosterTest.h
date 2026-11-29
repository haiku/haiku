/*
 * Copyright 2002-2026, Haiku, Inc. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#ifndef _APP_ROSTER_TEST_H_
#define _APP_ROSTER_TEST_H_


#include <AppFileInfo.h>
#include <Application.h>
#include <Autolock.h>
#include <File.h>
#include <FindDirectory.h>
#include <Handler.h>
#include <Looper.h>
#include <Message.h>
#include <MessageQueue.h>
#include <OS.h>
#include <Path.h>
#include <Roster.h>
#include <String.h>
#include <stdlib.h>
#include <utime.h>

#include "AppRunner.h"

#include <TestSuiteAddon.h>
#include <cppunit/TestFixture.h>
#include <cppunit/extensions/HelperMacros.h>


// message codes
enum {
	MSG_STARTED = 'strt', // "path": B_STRING_TYPE
	MSG_TERMINATED = 'term',
	MSG_MAIN_ARGS = 'args', // "argc": B_INT32_TYPE,
							// "argv": B_STRING_TYPE[]
	MSG_ARGV_RECEIVED = 'argv', // "argc": B_INT32_TYPE,
								// "argv": B_STRING_TYPE[]
	MSG_REFS_RECEIVED = 'refs', // "refs": B_REF_TYPE[]
	MSG_MESSAGE_RECEIVED = 'mesg', // "message": B_MESSAGE_TYPE
	MSG_QUIT_REQUESTED = 'quit',
	MSG_READY_TO_RUN = 'redy',
	MSG_1 = 'msg1',
	MSG_2 = 'msg2',
	MSG_3 = 'msg3',
	MSG_REPLY = 'rply',
};

// Argh, a macro! But that way, we avoid a compiler warning.
#define kDefaultTestAppSignature "application/x-vnd.obos-roster-launch-app-default"


class RosterTest : public CppUnit::TestFixture {
protected:
	const char* _GetTrashAppFile(const char* trashAppName)
	{
		static char trashAppFile[B_PATH_NAME_LENGTH];
		BPath path;
		CPPUNIT_ASSERT_EQUAL(B_OK, find_directory(B_TRASH_DIRECTORY, &path));
		CPPUNIT_ASSERT_EQUAL(B_OK, path.Append(trashAppName));
		strcpy(trashAppFile, path.Path());
		return trashAppFile;
	}

	void _InstallType(const char *type, const char *preferredApp = NULL,
				const char *snifferRule = NULL)
	{
		BMimeType mimeType(type);
		if (!mimeType.IsInstalled())
			CPPUNIT_ASSERT_EQUAL(B_OK, mimeType.Install());
		if (preferredApp)
			CPPUNIT_ASSERT_EQUAL(B_OK, mimeType.SetPreferredApp(preferredApp));
		if (snifferRule)
			CPPUNIT_ASSERT_EQUAL(B_OK, mimeType.SetSnifferRule(snifferRule));
	}

	entry_ref _RefForPath(const char *filename, bool traverse = true)
	{
		entry_ref ref;
		BEntry entry;
		CPPUNIT_ASSERT_EQUAL(B_OK, entry.SetTo(filename, traverse));
		CPPUNIT_ASSERT_EQUAL(B_OK, entry.GetRef(&ref));
		return ref;
	}

	entry_ref _RefForTeam(team_id team)
	{
		BRoster roster;
		app_info info;
		CPPUNIT_ASSERT_EQUAL(B_OK, roster.GetRunningAppInfo(team, &info));
		return info.ref;
	}

	entry_ref _CreateApp(const char* appToFind, const char *filename,
		const char *signature = NULL, bool install = false,
		bool makeExecutable = true, uint32 appFlags = B_SINGLE_LAUNCH)
	{
		if (appToFind) {
			BString testApp;
			CPPUNIT_ASSERT_EQUAL(B_OK, find_test_app(appToFind, &testApp));
			system((std::string("cp ") + testApp.String() + " " + filename).c_str());
		} else {
			system((std::string("touch ") + filename).c_str());
		}
		if (makeExecutable)
			system((std::string("chmod a+x ") + filename).c_str());
		BFile file;
		CPPUNIT_ASSERT_EQUAL(B_OK, file.SetTo(filename, B_READ_WRITE));
		BAppFileInfo appFileInfo;
		CPPUNIT_ASSERT_EQUAL(B_OK, appFileInfo.SetTo(&file));
		if (signature)
			CPPUNIT_ASSERT_EQUAL(B_OK, appFileInfo.SetSignature(signature));
		CPPUNIT_ASSERT_EQUAL(B_OK, appFileInfo.SetAppFlags(appFlags));
		if (install && signature)
			CPPUNIT_ASSERT_EQUAL(B_OK, BMimeType(signature).Install());
		// We write the signature into a separate attribute, just in case we
		// decide to also test files without BEOS:APP_SIG attribute.
		BString signatureString(signature);
		file.WriteAttrString("signature", &signatureString);
		return _RefForPath(filename);
	}

	entry_ref _CreateFile(const char *filename, const char *type,
		const char *preferredApp = NULL, const char *appHintPath = NULL,
		const char *contents = NULL)
	{
		if (contents)
			system((std::string("echo -n \"") + contents + "\" > " + filename).c_str());
		else
			system((std::string("touch ") + filename).c_str());
		if (type || preferredApp || appHintPath) {
			BFile file;
			CPPUNIT_ASSERT_EQUAL(B_OK, file.SetTo(filename, B_READ_WRITE));
			BNodeInfo nodeInfo;
			CPPUNIT_ASSERT_EQUAL(B_OK, nodeInfo.SetTo(&file));
			if (type)
				CPPUNIT_ASSERT_EQUAL(B_OK, nodeInfo.SetType(type));
			if (preferredApp)
				CPPUNIT_ASSERT_EQUAL(B_OK, nodeInfo.SetPreferredApp(preferredApp));
			if (appHintPath) {
				entry_ref appHint(_RefForPath(appHintPath));
				CPPUNIT_ASSERT_EQUAL(B_OK, nodeInfo.SetAppHint(&appHint));
			}
		}
		return _RefForPath(filename);
	}

	void _CheckAppType(const char *signature, const char *filename)
	{
		BMimeType type(signature);
		CPPUNIT_ASSERT(type.IsInstalled() == true);
		if (filename) {
			entry_ref appHint;
			CPPUNIT_ASSERT_EQUAL(B_OK, type.GetAppHint(&appHint));
			CPPUNIT_ASSERT(_RefForPath(filename) == appHint);
		}
	}

	void _SetFileTime(const char *filename, time_t time)
	{
		utimbuf buffer;
		buffer.actime = time;
		buffer.modtime = time;
		CPPUNIT_ASSERT(utime(filename, &buffer) == 0);
	}

	void _SetVersion(const char *filename, uint32 version)
	{
		version_info versionInfo = { 1, 1, 1, 1, version, "short1", "long1" };
		BFile file;
		CPPUNIT_ASSERT_EQUAL(B_OK, file.SetTo(filename, B_READ_WRITE));
		BAppFileInfo appFileInfo;
		CPPUNIT_ASSERT_EQUAL(B_OK, appFileInfo.SetTo(&file));
		CPPUNIT_ASSERT_EQUAL(B_OK, appFileInfo.SetVersionInfo(&versionInfo, B_APP_VERSION_KIND));
	}

	void _SetTypeAppHint(const char *signature, const char *filename)
	{
		BMimeType type(signature);
		if (!type.IsInstalled())
			CPPUNIT_ASSERT_EQUAL(B_OK, type.Install());
		entry_ref fileRef(_RefForPath(filename));
		CPPUNIT_ASSERT_EQUAL(B_OK, type.SetAppHint(&fileRef));
	}
};


class LaunchContext;


class RosterLaunchApp : public BApplication {
public:
	RosterLaunchApp(const char *signature)
		: BApplication(signature),
		fLaunchContext(NULL),
		fHandler(NULL)
	{
	}

	~RosterLaunchApp()
	{
		SetHandler(NULL);
	}

	BHandler *Handler() { return fHandler; }


public:
	LaunchContext	*fLaunchContext;
	BHandler		*fHandler;

	void SetHandler(BHandler *handler)
	{
		Lock();
		if (fHandler) {
			RemoveHandler(fHandler);
			delete fHandler;
			fHandler = NULL;
		}
		if (handler) {
			fHandler = handler;
			AddHandler(handler);
		}
		Unlock();
	}

public:
	LaunchContext *
	GetLaunchContext() const
	{
		return fLaunchContext;
	}

	void SetLaunchContext(LaunchContext *context)
	{
		fLaunchContext = context;
	}

	void MessageReceived(BMessage *message);
};


// TODO: inheriting from RosterTest here is not good, but needed to make helpers
// available
class LaunchCaller : public RosterTest {
public:
	LaunchCaller() : fNext(NULL) {}
	virtual ~LaunchCaller() { if (fNext) delete fNext;}

	virtual status_t operator()(const char *type, BList *messages, int32 argc,
								const char **argv, team_id *team) = 0;
	virtual int32 SupportsMessages() const { return 1; }
	virtual bool SupportsArgv() const { return SupportsMessages() == 0; }
	virtual bool SupportsRefs() const { return false; }
	virtual const entry_ref *Ref() const { return NULL; }

	virtual LaunchCaller &Clone()
	{
		LaunchCaller *newCaller = CloneInternal();
		newCaller->fNext = fNext;
		fNext = newCaller;
		return *newCaller;
	}

	virtual LaunchCaller *CloneInternal() = 0;

private:
	LaunchCaller	*fNext;
};


class LaunchContext {
public:
	LaunchContext()
		: fAppInfos(),
		fSleepers(),
		fLock(),
		fAppThread(B_ERROR),
		fTerminator(B_ERROR),
		fTerminating(false)
	{
		RosterLaunchApp *app = dynamic_cast<RosterLaunchApp*>(be_app);
		app->SetLaunchContext(this);
		app->Unlock();
		fAppThread = spawn_thread(AppThreadEntry, "app thread", B_NORMAL_PRIORITY,
								this);
		if (fAppThread >= 0) {
			status_t error = resume_thread(fAppThread);
			if (error != B_OK)
				printf("ERROR: Couldn't resume app thread: %s\n", strerror(error));
		} else
			printf("ERROR: Couldn't spawn app thread: %s\n", strerror(fAppThread));
	}

	~LaunchContext()
	{
		Terminate();
		// cleanup
		for (int32 i = 0; AppInfo *info = AppInfoAt(i); i++)
			delete info;
		for (int32 i = 0;
			BMessage *message = (BMessage*)fStandardMessages.ItemAt(i);
			i++) {
			delete message;
		}
	}

public:
	static const char *kStandardArgv[];
	static const int32 kStandardArgc;

public:

class Message {
public:
	BMessage	message;
	bigtime_t	when;
};


class Sleeper {
public:
	Sleeper() : fMessageCode(0), fSemaphore(-1) {}

	~Sleeper()
	{
		delete_sem(fSemaphore);
	}

	status_t Init(uint32 messageCode)
	{
		fMessageCode = messageCode;
		fSemaphore = create_sem(0, "sleeper sem");
		return (fSemaphore >= 0 ? B_OK : fSemaphore);
	}

	uint32 MessageCode() const { return fMessageCode; }

	status_t Sleep(bigtime_t timeout = B_INFINITE_TIMEOUT)
	{
		return acquire_sem_etc(fSemaphore, 1, B_RELATIVE_TIMEOUT, timeout);
	}

	status_t WakeUp()
	{
		return release_sem(fSemaphore);
	}

public:
	uint32		fMessageCode;
	sem_id		fSemaphore;
};


class AppInfo {
public:
	AppInfo(team_id team)
		: fTeam(team),
		  fMessenger(),
		  fMessages(),
		  fTerminating(false)
	{
	}

	~AppInfo()
	{
		for (int32 i = 0; Message *message = MessageAt(i); i++)
			delete message;
	}

	team_id Team() const
	{
		return fTeam;
	}

	void SetMessenger(BMessenger messenger)
	{
		fMessenger = messenger;
	}

	BMessenger Messenger() const
	{
		return fMessenger;
	}

	void Terminate()
	{
		if (!fTerminating && fMessenger.IsValid())
		{
			fTerminating = true;
			fMessenger.SendMessage(B_QUIT_REQUESTED);
		}
	}

	void AddMessage(const BMessage &_message)
	{
		Message *message = new Message;
		message->message = _message;
		message->when = system_time();
		fMessages.AddItem(message);
		NotifySleepers(_message.what);
	}

	Message *RemoveMessage(int32 index)
	{
		return (LaunchContext::Message*)fMessages.RemoveItem(index);
	}

	Message *MessageAt(int32 index) const
	{
		return (LaunchContext::Message*)fMessages.ItemAt(index);
	}

	Message *FindMessage(uint32 messageCode, int32 startIndex = 0) const
	{
		LaunchContext::Message *message = NULL;
		for (int32 i = startIndex; (message = MessageAt(i)) != NULL; i++) {
			if (message->message.what == messageCode)
				break;
		}
		return message;
	}

	void AddSleeper(Sleeper *sleeper)
	{
		fSleepers.AddItem(sleeper);
	}

	void RemoveSleeper(Sleeper *sleeper)
	{
		fSleepers.RemoveItem(sleeper);
	}

	void NotifySleepers(uint32 messageCode)
	{
		for (int32 i = 0;
			 Sleeper *sleeper = (Sleeper*)fSleepers.ItemAt(i);
			 i++) {
			if (sleeper->MessageCode() == messageCode)
				sleeper->WakeUp();
		}
	}

public:
	team_id		fTeam;
	BMessenger	fMessenger;
	BList		fMessages;
	bool		fTerminating;
	BList		fSleepers;
};

public:
	BList			fAppInfos;
	BList			fSleepers;
	mutable BLocker	fLock;
	thread_id		fAppThread;
	thread_id		fTerminator;
	bool			fTerminating;
	BList			fStandardMessages;

	void NotifySleepers(uint32 messageCode)
	{
		for (int32 i = 0; Sleeper *sleeper = (Sleeper*)fSleepers.ItemAt(i); i++) {
			if (sleeper->MessageCode() == messageCode)
				sleeper->WakeUp();
		}
	}

	void RemoveSleeper(Sleeper *sleeper)
	{
		fSleepers.RemoveItem(sleeper);
	}

	void AddSleeper(Sleeper *sleeper)
	{
		fSleepers.AddItem(sleeper);
	}

	Message* FindMessage(uint32 messageCode)
	{
		BAutolock _lock(fLock);
		Message *message = NULL;
		AppInfo *info = NULL;
		for (int32 i = 0; !message && (info = AppInfoAt(i)) != NULL; i++)
			message = info->FindMessage(messageCode);
		return message;
	}

	static int32
	TerminatorEntry(void *data)
	{
		return ((LaunchContext*)data)->Terminator();
	}

	static int32
	AppThreadEntry(void *)
	{
		be_app->Lock();
		be_app->Run();
		be_app->Unlock();
		return 0;
	}

	int32 Terminator()
	{
		bool allGone = false;
		while (!allGone) {
			allGone = true;
			fLock.Lock();
			for (int32 i = 0; AppInfo *info = AppInfoAt(i); i++) {
				team_info teamInfo;
				allGone &= (get_team_info(info->Team(), &teamInfo) != B_OK);
			}
			fLock.Unlock();
			if (!allGone)
				snooze(10000);
		}
		be_app->PostMessage(B_QUIT_REQUESTED, be_app);
		return 0;
	}

	void TerminateApp(AppInfo *info)
	{
		if (info)
			info->Terminate();
	}

	AppInfo* CreateAppInfo(team_id team, const BMessenger *messenger)
	{
		AppInfo *info = AppInfoFor(team);
		if (!info) {
			info = new AppInfo(team);
			fAppInfos.AddItem(info);
		}
		if (messenger && !info->Messenger().IsValid())
			info->SetMessenger(*messenger);
		return info;
	}

	AppInfo* CreateAppInfo(BMessenger messenger)
	{
		return CreateAppInfo(messenger.Team(), &messenger);
	}

	AppInfo* AppInfoFor(team_id team) const
	{
		for (int32 i = 0; AppInfo *info = AppInfoAt(i); i++) {
			if (info->Team() == team)
				return info;
		}
		return NULL;
	}

	AppInfo* AppInfoAt(int32 index) const
	{
		return (AppInfo*)fAppInfos.ItemAt(index);
	}

	BList* StandardMessages()
	{
		if (fStandardMessages.IsEmpty()) {
			fStandardMessages.AddItem(new BMessage(MSG_1));
			fStandardMessages.AddItem(new BMessage(MSG_2));
			fStandardMessages.AddItem(new BMessage(MSG_3));
		}
		return &fStandardMessages;
	}

	bool WaitForMessage(team_id team, uint32 messageCode, bool fromNow = false,
		bigtime_t timeout = B_INFINITE_TIMEOUT, int32 startIndex = 0)
	{
		status_t error = B_ERROR;
		fLock.Lock();
		if (AppInfo *info = AppInfoFor(team)) {
			error = B_OK;
			if (fromNow || !info->FindMessage(messageCode, startIndex)) {
				// add sleeper
				Sleeper *sleeper = new Sleeper;
				error = sleeper->Init(messageCode);
				if (error == B_OK) {
					info->AddSleeper(sleeper);
					fLock.Unlock();
					// sleep
					error = sleeper->Sleep(timeout);
					fLock.Lock();
					// remove sleeper
					info->RemoveSleeper(sleeper);
					delete sleeper;
				}
			}
		}
		fLock.Unlock();
		return (error == B_OK);
	}

	bool WaitForMessage(uint32 messageCode, bool fromNow = false,
		bigtime_t timeout = B_INFINITE_TIMEOUT)
	{
		status_t error = B_ERROR;
		fLock.Lock();
		error = B_OK;
		if (fromNow || !FindMessage(messageCode)) {
			// add sleeper
			Sleeper *sleeper = new Sleeper;
			error = sleeper->Init(messageCode);
			if (error == B_OK) {
				AddSleeper(sleeper);
				fLock.Unlock();
				// sleep
				error = sleeper->Sleep(timeout);
				fLock.Lock();
				// remove sleeper
				RemoveSleeper(sleeper);
				delete sleeper;
			}
		}
		fLock.Unlock();
		return (error == B_OK);
	}

	bool CheckRefsMessage(LaunchCaller &caller, team_id team, int32 &cookie,
		const entry_ref *refs, int32 count = 1)
	{
		BMessage *message = NextMessageFrom(team, cookie);
		bool result = (message && message->what == MSG_REFS_RECEIVED);
		if (result) {
			entry_ref ref;
			for (int32 i = 0; result && i < count; i++) {
				result = (message->FindRef("refs", i, &ref) == B_OK
						  && ref == refs[i]);
			}
		}
		return result;
	}

	bool CheckRefsMessage(LaunchCaller &caller, team_id team, int32 &cookie)
	{
		bool result = true;
		if (caller.SupportsRefs())
			result = CheckRefsMessage(caller, team, cookie, caller.Ref());
		return result;
	}

	bool CheckMessageMessage(LaunchCaller &caller, team_id team, int32 &cookie,
		const BMessage *expectedMessage)
	{
		BMessage *message = NextMessageFrom(team, cookie);
		bool result = (message && message->what == MSG_MESSAGE_RECEIVED);
		if (result) {
			BMessage sentMessage;
			result = (message->FindMessage("message", &sentMessage) == B_OK
					  && sentMessage.what == expectedMessage->what);
		}
		return result;
	}

	bool CheckMessageMessage(LaunchCaller &caller, team_id team, int32 &cookie,
		int32 index)
	{
		bool result = true;
		if (caller.SupportsMessages() > index && index < 3) {
			uint32 commands[] = { MSG_1, MSG_2, MSG_3 };
			BMessage message(commands[index]);
			result = CheckMessageMessage(caller, team, cookie, &message);
		}
		return result;
	}

	bool CheckMessageMessages(LaunchCaller &caller, team_id team, int32 &cookie)
	{
		BAutolock _lock(fLock);
		bool result = true;
		for (int32 i = 0; i < 3; i++)
			result &= CheckMessageMessage(caller, team, cookie, i);
		return result;
	}

	bool CheckArgsMessage(LaunchCaller &caller, team_id team, int32 &cookie,
		const entry_ref *appRef, const entry_ref *ref, int32 argc,
		const char **argv, uint32 messageCode)
	{
		BMessage *message = NextMessageFrom(team, cookie);
		bool result = (message && message->what == messageCode);
		int32 additionalRef = (ref ? 1 : 0);
		// check argc
		int32 foundArgc = -1;
		if (result) {
			result = (message->FindInt32("argc", &foundArgc) == B_OK
					  && foundArgc == argc + 1 + additionalRef);
		}
		// check argv[0] (the app file name)
		if (result) {
			BPath path;
			const char *arg = NULL;
			result = (path.SetTo(appRef) == B_OK
					  && message->FindString("argv", 0, &arg) == B_OK
					  && path == arg);
		}
		// check remaining argv
		for (int32 i = 1; result && i < argc; i++) {
			const char *arg = NULL;
			result = (message->FindString("argv", i, &arg) == B_OK
					  && !strcmp(arg, argv[i - 1]));
		}
		// check additional ref
		if (result && additionalRef) {
			BPath path;
			const char *arg = NULL;
			result = (path.SetTo(ref) == B_OK
					  && message->FindString("argv", argc + 1, &arg) == B_OK
					  && path == arg);
		}
		return result;
	}

	bool CheckArgvMessage(LaunchCaller &caller, team_id team, int32 &cookie,
		const entry_ref *appRef, const entry_ref *ref, int32 argc, const char **argv)
	{
		return CheckArgsMessage(caller, team, cookie, appRef, ref, argc, argv,
								MSG_ARGV_RECEIVED);
	}

	bool CheckArgvMessage(LaunchCaller &caller, team_id team, int32 &cookie,
		const entry_ref *appRef, int32 argc, const char **argv, bool useRef = true)
	{
		const entry_ref *ref = (useRef ? caller.Ref() : NULL);
		return CheckArgvMessage(caller, team, cookie, appRef, ref, argc, argv);
	}

	bool CheckArgvMessage(LaunchCaller &caller, team_id team, int32 &cookie,
		const entry_ref *appRef, bool useRef = true)
	{
		bool result = true;
		if (caller.SupportsArgv()) {
			result = CheckArgvMessage(caller, team, cookie, appRef, kStandardArgc,
									  kStandardArgv, useRef);
		}
		return result;
	}

	bool CheckMainArgsMessage(LaunchCaller &caller, team_id team, int32 &cookie,
		const entry_ref *appRef, int32 argc, const char **argv, bool useRef = true)
	{
		useRef &= caller.SupportsArgv() && argv && argc > 0;
		const entry_ref *ref = (useRef ? caller.Ref() : NULL);
		return CheckArgsMessage(caller, team, cookie, appRef, ref, argc, argv,
								MSG_MAIN_ARGS);
	}

	bool CheckMainArgsMessage(LaunchCaller &caller, team_id team, int32 &cookie,
		const entry_ref *appRef, bool useRef = true)
	{
		int32 argc = 0;
		const char **argv = NULL;
		if (caller.SupportsArgv()) {
			argc = kStandardArgc;
			argv = kStandardArgv;
		}
		return CheckMainArgsMessage(caller, team, cookie, appRef, argc, argv,
									useRef);
	}

	bool CheckNextMessage(LaunchCaller &caller, team_id team, int32 &cookie, uint32 what)
	{
		BMessage *message = NextMessageFrom(team, cookie);
		return (message && message->what == what);
	}

	BMessage* NextMessageFrom(team_id team, int32 &cookie, bigtime_t *time = NULL)
	{
		BAutolock _lock(fLock);
		BMessage *message = NULL;
		if (AppInfo *info = AppInfoFor(team)) {
			if (Message *contextMessage = info->MessageAt(cookie++))
				message = &contextMessage->message;
		}
		return message;
	}

	BMessenger AppMessengerFor(team_id team) const
	{
		BAutolock _lock(fLock);
		BMessenger result;
		if (AppInfoFor(team)) {
			// We need to do some hacking.
			BMessenger messenger;
			struct fake_messenger {
				port_id	fPort;
				int32	fHandlerToken;
				team_id	fTeam;
				int32	extra0;
				int32	extra1;
				bool	fPreferredTarget;
				bool	extra2;
				bool	extra3;
				bool	extra4;
			} &fake = *(fake_messenger*)&messenger;
			status_t error = B_OK;
			fake.fTeam = team;
			// find app looper port
			bool found = false;
			int32 cookie = 0;
			port_info info;
			while (error == B_OK && !found) {
				error = get_next_port_info(fake.fTeam, &cookie, &info);
				found = (error == B_OK
						 && (!strcmp("AppLooperPort", info.name)
						 	 || !strcmp("rAppLooperPort", info.name)));
			}
			// init messenger
			if (error == B_OK) {
				fake.fPort = info.port;
				fake.fHandlerToken = 0;
				fake.fPreferredTarget = true;
			}
			if (error == B_OK)
				result = messenger;
		}
		return result;
	}

	team_id TeamAt(int32 index) const
	{
		BAutolock _lock(fLock);
		team_id team = B_ERROR;
		if (AppInfo *info = AppInfoAt(index))
			team = info->Team();
		return team;
	}

	void TerminateApp(team_id team, bool wait = true)
	{
		fLock.Lock();
		if (AppInfo *info = AppInfoFor(team))
			TerminateApp(info);
		fLock.Unlock();
		if (wait)
			WaitForMessage(team, MSG_TERMINATED);
	}

	void Terminate()
	{
		fLock.Lock();
		if (!fTerminating) {
			fTerminating = true;
			// tell all test apps to quit
			for (int32 i = 0; AppInfo *info = AppInfoAt(i); i++)
				TerminateApp(info);
			// start terminator
			fTerminator = spawn_thread(TerminatorEntry, "terminator",
									   B_NORMAL_PRIORITY, this);
			if (fTerminator >= 0) {
				status_t error = resume_thread(fTerminator);
				if (error != B_OK) {
					printf("ERROR: Couldn't resume terminator thread: %s\n",
						   strerror(error));
				}
			} else {
				printf("ERROR: Couldn't spawn terminator thread: %s\n",
					   strerror(fTerminator));
			}
		}
		fLock.Unlock();
		// wait for the app to terminate
		int32 dummy;
		wait_for_thread(fAppThread, &dummy);
		wait_for_thread(fTerminator, &dummy);
	}


public:
	void HandleMessage(BMessage *message)
	{
		BAutolock _lock(fLock);
		switch (message->what) {
			case MSG_STARTED:
			case MSG_TERMINATED:
			case MSG_MAIN_ARGS:
			case MSG_ARGV_RECEIVED:
			case MSG_REFS_RECEIVED:
			case MSG_MESSAGE_RECEIVED:
			case MSG_QUIT_REQUESTED:
			case MSG_READY_TO_RUN:
			case MSG_1:
			case MSG_2:
			case MSG_3:
			case MSG_REPLY:
			{
				BMessenger messenger = message->ReturnAddress();
				// add the message to the respective team's message list
				// Note: catch messages that have not been sent by us or the
				// remote team. The R5 registrar seems to send a B_REPLY message
				// sometimes.
				team_id sender = -1;
				bool dontIgnore = false;
				if (message->FindInt32("sender", &sender) != B_OK
					|| sender == be_app->Team()
					|| sender == messenger.Team()
					|| (message->FindBool("don't ignore", &dontIgnore) == B_OK)
						&& dontIgnore) {
					AppInfo *info = CreateAppInfo(messenger);
					info->AddMessage(*message);
					if (fTerminating)
						TerminateApp(info);
				}
				NotifySleepers(message->what);
				break;
			}
			default:
				break;
		}
	}

	status_t operator()(LaunchCaller &caller, const char *type, BList *messages,
		int32 argc, const char **argv, team_id *team)
	{
		BAutolock _lock(fLock);
		status_t result = caller(type, messages, argc, argv, team);
		if (result == B_OK && team)
			CreateAppInfo(*team, NULL);
		return result;
	}

	status_t operator()(LaunchCaller &caller, const char *type, team_id *team)
	{
		BMessage message1(MSG_1);
		BMessage message2(MSG_2);
		BMessage message3(MSG_3);
		BList messages;
		messages.AddItem(&message1);
		messages.AddItem(&message2);
		messages.AddItem(&message3);
		return (*this)(caller, type, &messages, kStandardArgc, kStandardArgv, team);
	}
};


class RosterBroadcastHandler : public BHandler {
public:
	RosterBroadcastHandler() {}

	void MessageReceived(BMessage *message)
	{
		RosterLaunchApp *app = dynamic_cast<RosterLaunchApp*>(be_app);
		if (LaunchContext *launchContext = app->GetLaunchContext()) {
			message->AddInt32("original what", (int32)message->what);
			message->what = MSG_REPLY;
			launchContext->HandleMessage(message);
		}
	}
};


#endif // _APP_ROSTER_TEST_H_
