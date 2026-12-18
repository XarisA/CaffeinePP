#include "pch.h"
#include "args.h"
#include "caffeine_core.h"
#include "tray.h"

#include <Windows.h>

#include <chrono>
#include <csignal>
#include <iostream>
#include <string>
#include <thread>

using namespace std;

// Console state shared with the Ctrl+C handler
namespace
{
	CaffeineCore* g_activeCore = nullptr;

	void signalHandler(int signum)
	{
		if (g_activeCore != nullptr)
			g_activeCore->requestStop();
		signal(signum, SIG_DFL);
	}
}

void typeCharacter(char c)
{
	// Display the character
	cout << c << flush;

	// Typing-cadence pause for the typewriter effect
	this_thread::sleep_for(chrono::milliseconds(120));
}

int main(int argc, char* argv[])
{
	Options options;

	if (!parseArguments(argc, argv, options))
	{
		cout << "Run with -h to see the available arguments." << endl;
		ShowWindow(GetConsoleWindow(), SW_NORMAL);
		this_thread::sleep_for(chrono::milliseconds(1500));
		return EXIT_FAILURE;
	}

	// -h: print the reference and quit
	if (options.help)
	{
		printUsage();
		return EXIT_SUCCESS;
	}

	// Tray owns the message loop and the core lifecycle
	if (options.tray)
		return runTray(options);

	if (options.minimised)
		ShowWindow(GetConsoleWindow(), SW_MINIMIZE);
	if (options.hideConsole)
		ShowWindow(GetConsoleWindow(), SW_HIDE);

	// Hide cursor from cmd
	HANDLE g_out = GetStdHandle(STD_OUTPUT_HANDLE);
	CONSOLE_CURSOR_INFO cursorInfo;
	GetConsoleCursorInfo(g_out, &cursorInfo);
	cursorInfo.bVisible = false;
	SetConsoleCursorInfo(g_out, &cursorInfo);

	// Engine: owns the stay-awake loop; console supplies only the display
	CaffeineCore core(options);

	core.onTick = [&g_out, &options](int elapsed)
	{
		if (options.simulateKeypress)
		{
			system("cls");
			cout << "Caffeine++ is running" << endl;
			cout << "Use Control-C to stop this service and restore previous state" << endl;

			const string output = "\rElapsed " + to_string(elapsed) + " seconds";
			for (char c : output)
			{
				if (GetConsoleWindow() == GetForegroundWindow())
					typeCharacter(c);
			}
		}
		else
		{
			cout << "\rElapsed " << elapsed << " seconds";
		}
	};

	// Add signal interrupt
	g_activeCore = &core;
	signal(SIGINT, signalHandler);

	// Inform user
	cout << "Caffeine++ is running" << endl;
	cout << "Use Control-C to stop this service and restore previous state" << endl;

	// Run Caffeine++
	core.run();

	// Restore cursor visibility before exiting
	cursorInfo.bVisible = true;
	SetConsoleCursorInfo(g_out, &cursorInfo);

	return EXIT_SUCCESS;
}
