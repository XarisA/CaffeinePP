#ifndef CAFFEINE_CORE_H
#define CAFFEINE_CORE_H

#include <atomic>
#include <functional>

#include "args.h"

// Shared engine behind every frontend
class CaffeineCore
{
public:
	explicit CaffeineCore(const Options& options);

	// Called once per loop tick with the number of elapsed seconds.
	// Invoked on the thread that called run().
	std::function<void(int elapsedSeconds)> onTick;

	void requestStop();

	bool stopRequested() const;

	// Blocks, keeping the system awake until the configured timer elapses or a stop is requested. 
	// Clears the execution state before returning.
	void run();

private:
	void runPeriodic();		// 1 Hz SetThreadExecutionState loop
	void runKeypress();		// 0.5 Hz loop + injected idle keystroke

	Options m_options;
	std::atomic<bool> m_stopRequested{false};
};

#endif // CAFFEINE_CORE_H
