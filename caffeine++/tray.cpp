#include "pch.h"
#include "tray.h"
#include "caffeine_core.h"
#include "resource.h"

#include <Windows.h>
#include <shellapi.h>

#include <memory>
#include <thread>

namespace
{
	constexpr UINT kTrayIconId = 1;
	constexpr UINT kTrayCallback = WM_APP + 1;
	constexpr UINT kWorkerDone = WM_APP + 2;
	constexpr UINT kMenuToggle = 1001;
	constexpr UINT kMenuExit = 1002;

	const UINT g_taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

	struct TrayState
	{
		HWND hwnd = nullptr;
		HINSTANCE instance = nullptr;
		HICON iconActive = nullptr;	
		HICON iconInactive = nullptr;

		Options options;
		std::unique_ptr<CaffeineCore> core;
		std::thread worker;
		bool workerActive = false;		// worker thread exists (maybe finishing)
		bool stopRequested = false;		// worker is being stopped on purpose

		bool enabled = false;
	};

	NOTIFYICONDATAW makeNotifyData(const TrayState& state)
	{
		NOTIFYICONDATAW nid{};
		nid.cbSize = sizeof(nid);
		nid.hWnd = state.hwnd;
		nid.uID = kTrayIconId;
		nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
		nid.uCallbackMessage = kTrayCallback;
		nid.hIcon = state.enabled ? state.iconActive : state.iconInactive;
		lstrcpynW(nid.szTip, state.enabled ? L"Caffeine++ (enabled)" : L"Caffeine++ (disabled)", ARRAYSIZE(nid.szTip));
		return nid;
	}

	void updateIcon(const TrayState& state)
	{
		NOTIFYICONDATAW nid = makeNotifyData(state);
		Shell_NotifyIconW(NIM_MODIFY, &nid);
	}

	void startWorker(TrayState& state)
	{
		state.stopRequested = false;
		state.core = std::make_unique<CaffeineCore>(state.options);
		state.workerActive = true;
		state.worker = std::thread([&state]()
		{
			state.core->run();
			PostMessageW(state.hwnd, kWorkerDone, 0, 0);
		});
	}

	void setEnabled(TrayState& state, bool on)
	{
		if (state.enabled == on)
			return;

		state.enabled = on;

		if (on)
		{
			if (!state.workerActive)
				startWorker(state);
		}
		else if (state.workerActive && state.core)
		{
			state.stopRequested = true;
			state.core->requestStop();
		}

		updateIcon(state);
	}

	void showMenu(const TrayState& state)
	{
		HMENU menu = CreatePopupMenu();
		if (menu == nullptr)
			return;

		AppendMenuW(menu, MF_STRING | (state.enabled ? MF_CHECKED : MF_UNCHECKED), kMenuToggle, L"Enable");
		AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
		AppendMenuW(menu, MF_STRING, kMenuExit, L"Exit");

		POINT cursor{};
		GetCursorPos(&cursor);

		SetForegroundWindow(state.hwnd);
		TrackPopupMenu(menu, TPM_RIGHTBUTTON, cursor.x, cursor.y, 0, state.hwnd, nullptr);
		PostMessageW(state.hwnd, WM_NULL, 0, 0);
		DestroyMenu(menu);
	}

	void requestExit(TrayState& state)
	{
		if (state.workerActive && state.core)
		{
			state.stopRequested = true;
			state.core->requestStop();
		}

		if (state.worker.joinable())
			state.worker.join();

		state.workerActive = false;
		state.core.reset();

		if (state.hwnd != nullptr)
			DestroyWindow(state.hwnd);
	}

	LRESULT CALLBACK trayWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
	{
		if (msg == WM_NCCREATE)
		{
			const auto* cs = reinterpret_cast<const CREATESTRUCTW*>(lParam);
			auto* state = static_cast<TrayState*>(cs->lpCreateParams);
			SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
			state->hwnd = hwnd;
			return DefWindowProcW(hwnd, msg, wParam, lParam);
		}

		auto* state = reinterpret_cast<TrayState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
		if (state == nullptr)
			return DefWindowProcW(hwnd, msg, wParam, lParam);

		if (msg == g_taskbarCreated)
		{
			// Explorer restarted: put the icon back.
			NOTIFYICONDATAW nid = makeNotifyData(*state);
			Shell_NotifyIconW(NIM_ADD, &nid);
			return 0;
		}

		switch (msg)
		{
		case kTrayCallback:
			if (lParam == WM_RBUTTONUP || lParam == WM_CONTEXTMENU)
				showMenu(*state);
			else if (lParam == WM_LBUTTONDBLCLK)
				setEnabled(*state, !state->enabled);
			return 0;

		case WM_COMMAND:
			switch (LOWORD(wParam))
			{
			case kMenuToggle:
				setEnabled(*state, !state->enabled);
				break;
			case kMenuExit:
				requestExit(*state);
				break;
			default:
				break;
			}
			return 0;

		case kWorkerDone:
			if (state->worker.joinable())
				state->worker.join();
			state->workerActive = false;
			state->core.reset();

			if (!state->stopRequested)
			{
				// Stopped on its own: the timer elapsed => pause
				state->enabled = false;
				updateIcon(*state);
			}
			else if (state->enabled)
			{
				// Disabled and re-enabled while the old worker was winding down.
				startWorker(*state);
			}
			return 0;

		case WM_DESTROY:
		{
			NOTIFYICONDATAW nid = makeNotifyData(*state);
			Shell_NotifyIconW(NIM_DELETE, &nid);
			PostQuitMessage(0);
			return 0;
		}

		default:
			break;
		}

		return DefWindowProcW(hwnd, msg, wParam, lParam);
	}
}

int runTray(const Options& options)
{
	if (const HWND console = GetConsoleWindow())
		ShowWindow(console, SW_HIDE);

	TrayState state;
	state.options = options;
	state.options.simulateKeypress = false;	// keystroke injection makes no sense => hidden
	state.instance = GetModuleHandleW(nullptr);

	const int iconSize = GetSystemMetrics(SM_CXSMICON);
	state.iconActive = static_cast<HICON>(LoadImageW(state.instance, MAKEINTRESOURCEW(IDI_ICON1), IMAGE_ICON, iconSize, iconSize, LR_SHARED));
	state.iconInactive = static_cast<HICON>(LoadImageW(state.instance, MAKEINTRESOURCEW(IDI_ICON2), IMAGE_ICON, iconSize, iconSize, LR_SHARED));

	const wchar_t* className = L"CaffeinePPTrayWindow";

	WNDCLASSEXW wc{};
	wc.cbSize = sizeof(wc);
	wc.lpfnWndProc = trayWndProc;
	wc.hInstance = state.instance;
	wc.lpszClassName = className;

	if (RegisterClassExW(&wc) == 0)
		return EXIT_FAILURE;

	// A hidden top-level window so it also receives the broadcast TaskbarCreated message.
	HWND hwnd = CreateWindowExW(0, className, L"Caffeine++", WS_OVERLAPPEDWINDOW,
		0, 0, 0, 0, nullptr, nullptr, state.instance, &state);
	if (hwnd == nullptr)
		return EXIT_FAILURE;

	state.enabled = true;
	NOTIFYICONDATAW nid = makeNotifyData(state);
	if (!Shell_NotifyIconW(NIM_ADD, &nid))
	{
		DestroyWindow(hwnd);
		return EXIT_FAILURE;
	}

	startWorker(state);

	MSG msg{};
	while (GetMessageW(&msg, nullptr, 0, 0) > 0)
	{
		TranslateMessage(&msg);
		DispatchMessageW(&msg);
	}

	return EXIT_SUCCESS;
}
