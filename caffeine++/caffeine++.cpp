#include "pch.h"
#include "args.h"

#include <Windows.h>

#include <chrono>
#include <csignal>
#include <iostream>
#include <string>
#include <thread>

using namespace std;

// Console state shared with the Ctrl+C handler
HANDLE g_out = GetStdHandle(STD_OUTPUT_HANDLE);
CONSOLE_CURSOR_INFO g_cursorInfo;


volatile sig_atomic_t g_stopRequested = 0;
sig_atomic_t g_exitStatus = EXIT_SUCCESS;

void signalHandler(int signum)
{
	g_stopRequested = 1;
	g_exitStatus = static_cast<sig_atomic_t>(signum);
}

void typeCharacter(char c)
{
	// Display the character
	cout << c << flush;

	const SHORT vkScan = VkKeyScanA(c);
	if (vkScan == -1)
	{
		// No mapping for this character on the current layout... skip simulation
		return;
	}

	const BYTE vk = static_cast<BYTE>(vkScan & 0xFF);
	const bool needsShift = (vkScan & 0x0100) != 0;

	// Simulate key press (with Shift if the character requires it)
	if (needsShift)
		keybd_event(VK_SHIFT, 0, 0, 0);
	keybd_event(vk, 0, 0, 0);

	// Pause for a short duration
	this_thread::sleep_for(chrono::milliseconds(120));

	// Simulate key release
	keybd_event(vk, 0, KEYEVENTF_KEYUP, 0);
	if (needsShift)
		keybd_event(VK_SHIFT, 0, KEYEVENTF_KEYUP, 0);
}

int main(int argc, char* argv[])
{
	Options options;

	if (!parseArguments(argc, argv, options))
	{
		ShowWindow(GetConsoleWindow(), SW_NORMAL);
		this_thread::sleep_for(chrono::milliseconds(1500));
		return EXIT_FAILURE;
	}

	if (options.minimised)
		ShowWindow(GetConsoleWindow(), SW_MINIMIZE);
	if (options.hideConsole)
		ShowWindow(GetConsoleWindow(), SW_HIDE);

	// Hide cursor from cmd
	GetConsoleCursorInfo(g_out, &g_cursorInfo);
	g_cursorInfo.bVisible = false;
	SetConsoleCursorInfo(g_out, &g_cursorInfo);

	// Add signal interrupt
	signal(SIGINT, signalHandler);

	// Inform user
	cout << "Caffeine++ is running" << endl;
	cout << "Use Control-C to stop this service and restore previous state" << endl;

	// Run Caffeine++
	const time_t start = time(nullptr);

	if (options.simulateKeypress)
	{
		system("cls");
		while (!g_stopRequested)
		{
			const int elapsed = static_cast<int>(difftime(time(nullptr), start));
			if (options.timer > 0.0 && elapsed >= options.timer)
				break;

			SetThreadExecutionState(ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED | ES_AWAYMODE_REQUIRED);

			cout << "Caffeine++ is running" << endl;
			cout << "Use Control-C to stop this service and restore previous state" << endl;

			const string output = "\rElapsed " + to_string(elapsed) + " seconds";
			for (char c : output)
			{
				if (GetConsoleWindow() == GetForegroundWindow())
					typeCharacter(c);
			}

			this_thread::sleep_for(chrono::seconds(2));
			system("cls");
		}
	}
	else
	{
		while (!g_stopRequested)
		{
			const int elapsed = static_cast<int>(difftime(time(nullptr), start));
			cout << "\rElapsed " << elapsed << " seconds";
			if (options.timer > 0.0 && elapsed >= options.timer)
				break;

			SetThreadExecutionState(ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED | ES_AWAYMODE_REQUIRED);
			this_thread::sleep_for(chrono::seconds(1));
		}
	}

	// Stop keeping the system awake: clear the ES_*_REQUIRED flags
	SetThreadExecutionState(ES_CONTINUOUS);

	g_cursorInfo.bVisible = true;
	SetConsoleCursorInfo(g_out, &g_cursorInfo);
	return static_cast<int>(g_exitStatus);
}
