// Usage: args_tests.exe <path to caffeine++.exe>
// Returns 0 when every case passes, 1 otherwise.

#include <Windows.h>

#include <cstdio>
#include <iostream>
#include <string>
#include <vector>

namespace
{
	struct InvalidCase
	{
		std::string description;
		std::vector<std::wstring> arguments;
		std::string expectedMessage;
	};

	struct ValidCase
	{
		std::string description;
		std::vector<std::wstring> arguments;
		DWORD expectedSeconds;			// upper bound for the run
	};

	struct Result
	{
		DWORD exitCode = 0;
		std::string stdoutText;
		DWORD elapsedMs = 0;
		bool timedOut = false;
	};

	std::wstring quoteArgument(const std::wstring& arg)
	{
		if (!arg.empty() && arg.find_first_of(L" \t\"") == std::wstring::npos)
			return arg;

		std::wstring quoted = L"\"";
		for (const wchar_t c : arg)
		{
			if (c == L'"')
				quoted += L"\\\"";
			else
				quoted += c;
		}
		quoted += L"\"";
		return quoted;
	}

	// Returns false when the executable could not be started at all
	bool runProcess(const std::wstring& executable, const std::vector<std::wstring>& arguments, DWORD timeoutMs, Result& result)
	{
		result = Result{};

		// Child writes to a pipe we read; avoids leaving a console window.
		SECURITY_ATTRIBUTES sa{ sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE };
		HANDLE readPipe = nullptr;
		HANDLE writePipe = nullptr;
		if (!CreatePipe(&readPipe, &writePipe, &sa, 0))
			return false;

		SetHandleInformation(readPipe, HANDLE_FLAG_INHERIT, 0);

		STARTUPINFOW si{};
		si.cb = sizeof(si);
		si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
		si.wShowWindow = SW_HIDE;
		si.hStdOutput = writePipe;
		si.hStdError = writePipe;
		si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);

		std::wstring commandLine = quoteArgument(executable);
		for (const auto& arg : arguments)
		{
			commandLine += L" ";
			commandLine += quoteArgument(arg);
		}

		std::vector<wchar_t> commandLineBuffer(commandLine.begin(), commandLine.end());
		commandLineBuffer.push_back(L'\0');

		PROCESS_INFORMATION pi{};
		const BOOL created = CreateProcessW(
			executable.c_str(),
			commandLineBuffer.data(),
			nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi);

		CloseHandle(writePipe);

		if (!created)
		{
			CloseHandle(readPipe);
			return false;
		}

		const ULONGLONG startedAt = GetTickCount64();

		// Drain the pipe on this thread while the child runs
		DWORD waitResult = WAIT_TIMEOUT;
		for (;;)
		{
			char buffer[512];
			DWORD read = 0;
			const BOOL ok = ReadFile(readPipe, buffer, sizeof(buffer) - 1, &read, nullptr);
			if (read > 0)
				result.stdoutText.append(buffer, read);
			if (!ok)
				break;

			waitResult = WaitForSingleObject(pi.hProcess, 50);
			if (waitResult == WAIT_OBJECT_0)
			{
				// Drain whatever is still buffered after exit
				while (ReadFile(readPipe, buffer, sizeof(buffer) - 1, &read, nullptr) && read > 0)
					result.stdoutText.append(buffer, read);
				break;
			}

			if (GetTickCount64() - startedAt > timeoutMs)
			{
				TerminateProcess(pi.hProcess, 1);
				result.timedOut = true;
				break;
			}
		}

		WaitForSingleObject(pi.hProcess, INFINITE);
		result.elapsedMs = static_cast<DWORD>(GetTickCount64() - startedAt);
		GetExitCodeProcess(pi.hProcess, &result.exitCode);

		CloseHandle(readPipe);
		CloseHandle(pi.hThread);
		CloseHandle(pi.hProcess);
		return true;
	}

	// Show a wide (UTF-16) path in a narrow diagnostic.
	std::string narrow(const std::wstring& wide)
	{
		std::string out;
		for (const wchar_t c : wide)
			out += static_cast<char>(c < 0x80 ? c : '?');
		return out;
	}

	bool contains(const std::string& haystack, const std::string& needle)
	{
		return haystack.find(needle) != std::string::npos;
	}

	std::vector<InvalidCase> invalidCases()
	{
		return {
			{ "unknown argument",           { L"-x" },          "Invalid argument -x" },
			{ "missing timer value",        { L"-t" },          "Missing value for -t" },
			{ "non-numeric timer",          { L"-t", L"abc" },  "Invalid value 'abc'" },
			{ "zero timer",                 { L"-t", L"0" },    "Invalid value '0'" },
			{ "negative timer",             { L"-t", L"-5" },   "Invalid value '-5'" },
			{ "nan timer",                  { L"-t", L"nan" },  "Invalid value 'nan'" },
			{ "inf timer",                  { L"-t", L"inf" },  "Invalid value 'inf'" },
			{ "overflow timer",             { L"-t", L"1e400" },"Invalid value '1e400'" },
			{ "long form missing value",    { L"-timer" },      "Missing value for -timer" },
		};
	}

	std::vector<ValidCase> validCases()
	{
		return {
			{ "short timer",        { L"-t", L"2" },       4 },
			{ "long timer flag",    { L"-timer", L"2" },   4 },
			{ "keypress short",     { L"-k", L"-t", L"3" }, 6 },
		};
	}
}

int wmain(int argc, wchar_t* argv[])
{
	if (argc < 2)
	{
		std::wcerr << L"Usage: args_tests.exe <path to caffeine++.exe>\n";
		return 2;
	}

	const std::wstring executable = argv[1];

	int passed = 0;
	int failed = 0;

	auto report = [&](bool ok, const std::string& description, const std::string& detail)
	{
		if (ok)
		{
			std::cout << "  PASS  " << description << "\n";
			++passed;
		}
		else
		{
			std::cout << "  FAIL  " << description << "  (" << detail << ")\n";
			++failed;
		}
	};

	std::cout << "Invalid invocations (expect exit code 1 + message)\n";
	for (const auto& testCase : invalidCases())
	{
		Result r;
		const bool started = runProcess(executable, testCase.arguments, 5000, r);

		std::string detail;
		bool ok = true;

		if (!started)
		{
			ok = false;
			detail = "could not start '" + narrow(executable) + "'";
		}
		else if (r.timedOut)
		{
			ok = false;
			detail = "timed out";
		}
		else if (r.exitCode != 1)
		{
			ok = false;
			detail = "exit code " + std::to_string(r.exitCode) + ", expected 1";
		}
		else if (!contains(r.stdoutText, testCase.expectedMessage))
		{
			ok = false;
			detail = "expected message '" + testCase.expectedMessage + "' not in output: " + r.stdoutText;
		}

		report(ok, testCase.description, detail);

		if (!started)
		{
			std::cout << "        aborting: the executable path in the first argument could not be started.\n";
			return 1;
		}
	}

	std::cout << "Valid invocations (expect exit code 0 within the time bound)\n";
	for (const auto& testCase : validCases())
	{
		const DWORD timeoutMs = testCase.expectedSeconds * 1000 + 5000;
		Result r;
		const bool started = runProcess(executable, testCase.arguments, timeoutMs, r);

		std::string detail;
		bool ok = true;

		if (!started)
		{
			ok = false;
			detail = "could not start the executable";
		}
		else if (r.timedOut)
		{
			ok = false;
			detail = "timed out";
		}
		else if (r.exitCode != 0)
		{
			ok = false;
			detail = "exit code " + std::to_string(r.exitCode) + ", expected 0";
		}
		else if (r.elapsedMs > static_cast<DWORD>(testCase.expectedSeconds) * 1000)
		{
			ok = false;
			detail = "took " + std::to_string(r.elapsedMs) + " ms, expected <= " + std::to_string(testCase.expectedSeconds * 1000) + " ms";
		}

		report(ok, testCase.description, detail);
	}

	std::cout << "\n" << passed << " passed, " << failed << " failed\n";
	return failed == 0 ? 0 : 1;
}
