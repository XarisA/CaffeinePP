#include "args.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

using namespace std;

void printUsage()
{
	cout << "caffeine++ prevents the system from entering the power-saving mode." << endl;
	cout << endl;
	cout << "arguments:" << endl;
	cout << "  -m,       -start-minimised       start with the window minimized" << endl;
	cout << "  -t time,  -timer                 runs for a specific time in seconds" << endl;
	cout << "  -i,       -hide-console          hide cmd" << endl;
	cout << "  -k,       -simulate-keypress     Simulate key process in the console" << endl;
	cout << "  -y,       -tray, --tray          run in the notification area (tray icon)" << endl;
	cout << "  -h,       -help, --help          show this help and exit" << endl;
}

bool parseArguments(int argc, char* argv[], Options& options)
{
	for (int i = 1; i < argc; ++i)
	{
		const string arg = argv[i];

		if (arg == "-m" || arg == "-start-minimised")
		{
			options.minimised = true;
		}
		else if (arg == "-t" || arg == "-timer")
		{
			if (i + 1 >= argc)
			{
				cout << "Missing value for " << arg << ", expected: " << arg << " <seconds>" << endl;
				return false;
			}

			const string input = argv[i + 1];
			char* parseEnd = nullptr;
			const double seconds = strtod(input.c_str(), &parseEnd);

			const bool fullyParsed = parseEnd != nullptr && *parseEnd == '\0';
			if (!fullyParsed || !std::isfinite(seconds) || seconds <= 0.0)
			{
				cout << "Invalid value '" << input << "' for " << arg << ", expected: " << arg << " <positive seconds>" << endl;
				return false;
			}
			options.timer = seconds;
			++i;
		}
		else if (arg == "-i" || arg == "-hide-console")
		{
			options.hideConsole = true;
		}
		else if (arg == "-k" || arg == "-simulate-keypress")
		{
			options.simulateKeypress = true;
		}
		else if (arg == "-y" || arg == "-tray" || arg == "--tray")
		{
			options.tray = true;
		}
		else if (arg == "-h" || arg == "-help" || arg == "--help")
		{
			options.help = true;
			return true;
		}
		else
		{
			cout << "Invalid argument " << arg << ", please try again." << endl;
			return false;
		}
	}

	if (options.tray)
	{
		// The tray has no console -k is ignored
		options.simulateKeypress = false;
	}
	return true;
}
