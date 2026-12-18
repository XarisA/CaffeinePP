#include "pch.h"
#include "caffeine_core.h"

#include <Windows.h>

#include <chrono>
#include <thread>

using namespace std;

namespace
{
	constexpr chrono::milliseconds kKeypressPause{ 2000 };

	// Wall-clock seconds since the given start point.
	int elapsedSince(const chrono::steady_clock::time_point& start)
	{
		const auto elapsed = chrono::steady_clock::now() - start;
		return static_cast<int>(chrono::duration_cast<chrono::seconds>(elapsed).count());
	}
}

CaffeineCore::CaffeineCore(const Options& options)
	: m_options(options)
{
}

void CaffeineCore::requestStop()
{
	m_stopRequested.store(true, memory_order_relaxed);
}

bool CaffeineCore::stopRequested() const
{
	return m_stopRequested.load(memory_order_relaxed);
}

void CaffeineCore::run()
{
	if (m_options.simulateKeypress)
		runKeypress();
	else
		runPeriodic();

	// Stop keeping the system awake: clear the ES_*_REQUIRED flags
	SetThreadExecutionState(ES_CONTINUOUS);
}

void CaffeineCore::runPeriodic()
{
	const auto start = chrono::steady_clock::now();

	while (!stopRequested())
	{
		const int elapsed = elapsedSince(start);

		if (m_options.timer > 0.0 && elapsed >= m_options.timer)
			break;

		if (onTick)
			onTick(elapsed);

		SetThreadExecutionState(ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED | ES_AWAYMODE_REQUIRED);

		this_thread::sleep_for(chrono::seconds(1));
	}
}

void CaffeineCore::runKeypress()
{
	const auto start = chrono::steady_clock::now();

	while (!stopRequested())
	{
		const int elapsed = elapsedSince(start);

		if (m_options.timer > 0.0 && elapsed >= m_options.timer)
			break;

		if (onTick)
			onTick(elapsed);

		SetThreadExecutionState(ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED | ES_AWAYMODE_REQUIRED);

		keybd_event(VK_F15, 0, 0, 0);
		keybd_event(VK_F15, 0, KEYEVENTF_KEYUP, 0);

		this_thread::sleep_for(kKeypressPause);
	}
}
