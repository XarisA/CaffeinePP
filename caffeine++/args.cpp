#include "args.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

using namespace std;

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
		else
		{
			cout << "Invalid argument " << arg << ", please try again." << endl;
			return false;
		}
	}
	return true;
}
