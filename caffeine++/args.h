#ifndef ARGS_H
#define ARGS_H

// Command-line options
struct Options
{
	bool minimised = false;
	bool hideConsole = false;
	bool simulateKeypress = false;
	bool tray = false;
	bool help = false;
	double timer = 0.0; // 0.0 => run until stopped manually
};

// Parses argv[1..argc-1] into options.
// Prints a diagnostic to stdout and returns false on any invalid input.
bool parseArguments(int argc, char* argv[], Options& options);

// Prints the command-line reference to stdout.
void printUsage();

#endif
