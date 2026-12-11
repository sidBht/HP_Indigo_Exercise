#include "ProgressWindow.h"
#include <commctrl.h>

namespace {

enum {
    IDC_CANCEL = 101,
    WM_PROGRESS = WM_APP + 1,
    WM_CLOSE_WINDOW = WM_APP + 2
};

const wchar_t* WINDOW_CLASS = L"ProgressBarExerciseWindow";
const int WINDOW_W = 460;
const int WINDOW_H = 180;

HWND g_hwnd = NULL;
HANDLE g_cancelEvent = NULL;
HWND g_progress = NULL;
HWND g_percentText = NULL;
HWND g_statusText = NULL;

HWND makeControl(HWND parent, const wchar_t* className, const wchar_t* text,
                 DWORD style, int x, int y, int w, int h, int id) {
    return CreateWindowW(className, text, WS_CHILD | WS_VISIBLE | style,
                         x, y, w, h, parent, (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
}

void markCancelled() {
    if (g_cancelEvent != NULL) {
        SetEvent(g_cancelEvent);
    }
}

void cleanup(HWND window) {
    MSG quit;
    if (window != NULL) {
        DestroyWindow(window);
        PeekMessageW(&quit, NULL, WM_QUIT, WM_QUIT, PM_REMOVE);
    }
    if (g_cancelEvent != NULL) {
        CloseHandle(g_cancelEvent);
        g_cancelEvent = NULL;
    }
}

DWORD WINAPI runProcess(LPVOID) {
    int percent;
    for (percent = 0; percent <= 100; ++percent) {
        if (isCancelled()) {
            return 0;
        }
        updateProgress(percent);
        if (WaitForSingleObject(g_cancelEvent, percent == 100 ? 400 : 50) != WAIT_TIMEOUT) {
            return 0;
        }
    }
    closeWindow();
    return 0;
}

void choosePosition(HWND console, int* x, int* y) {
    MONITORINFO info;
    RECT consoleRect;
    HMONITOR monitor = MonitorFromWindow(console != NULL ? console : GetDesktopWindow(), MONITOR_DEFAULTTONEAREST);

    *x = CW_USEDEFAULT;
    *y = CW_USEDEFAULT;
    info.cbSize = sizeof(info);
    if (monitor == NULL || !GetMonitorInfoW(monitor, &info)) {
        return;
    }

    if (console != NULL && !IsIconic(console) && GetWindowRect(console, &consoleRect)) {
        *x = consoleRect.left + (consoleRect.right - consoleRect.left - WINDOW_W) / 2;
        *y = consoleRect.bottom - WINDOW_H - 40;
    } else {
        *x = info.rcWork.left + (info.rcWork.right - info.rcWork.left - WINDOW_W) / 2;
        *y = info.rcWork.top + (info.rcWork.bottom - info.rcWork.top - WINDOW_H) / 2;
    }

    if (*x < info.rcWork.left) *x = info.rcWork.left;
    if (*y < info.rcWork.top) *y = info.rcWork.top;
    if (*x > info.rcWork.right - WINDOW_W) *x = info.rcWork.right - WINDOW_W;
    if (*y > info.rcWork.bottom - WINDOW_H) *y = info.rcWork.bottom - WINDOW_H;
}

LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    int percent;
    wchar_t text[8];

    switch (message) {
    case WM_CREATE:
        g_statusText = makeControl(window, L"STATIC", L"Working...", SS_LEFT, 20, 16, 300, 20, 0);
        g_percentText = makeControl(window, L"STATIC", L"0%", SS_RIGHT, 330, 16, 90, 20, 0);
        g_progress = makeControl(window, PROGRESS_CLASSW, NULL, 0, 20, 48, 400, 22, 0);
        makeControl(window, L"BUTTON", L"Cancel", WS_TABSTOP | BS_DEFPUSHBUTTON, 320, 86, 100, 28, IDC_CANCEL);
        if (g_progress == NULL || g_percentText == NULL) {
            return -1;
        }
        SendMessageW(g_progress, PBM_SETRANGE32, 0, 100);
        return 0;

    case WM_PROGRESS:
        percent = (int)wParam;
        SendMessageW(g_progress, PBM_SETPOS, percent, 0);
        wsprintfW(text, L"%d%%", percent);
        SetWindowTextW(g_percentText, text);
        if (percent == 100) {
            SetWindowTextW(g_statusText, L"Completed");
        }
        return 0;

    case WM_CLOSE_WINDOW:
        DestroyWindow(window);
        return 0;

    case WM_COMMAND:
        if (LOWORD(wParam) != IDC_CANCEL) {
            break;
        }
    case WM_CLOSE:
        markCancelled();
        DestroyWindow(window);
        return 0;

    case WM_DESTROY:
        g_hwnd = NULL;
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(window, message, wParam, lParam);
}

}  // namespace

void updateProgress(int percent) {
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    if (g_hwnd != NULL) {
        PostMessageW(g_hwnd, WM_PROGRESS, (WPARAM)percent, 0);
    }
}

void closeWindow() {
    if (g_hwnd != NULL) {
        PostMessageW(g_hwnd, WM_CLOSE_WINDOW, 0, 0);
    }
}

bool isCancelled() {
    return g_cancelEvent != NULL && WaitForSingleObject(g_cancelEvent, 0) == WAIT_OBJECT_0;
}

int showProgressWindow(HWND console) {
    WNDCLASSW windowClass;
    INITCOMMONCONTROLSEX controls;
    HINSTANCE instance;
    HWND window;
    HANDLE worker;
    MSG message;
    int x;
    int y;
    int getResult;
    BOOL cancelled;

    g_hwnd = NULL;
    g_cancelEvent = NULL;

    controls.dwSize = sizeof(controls);
    controls.dwICC = ICC_PROGRESS_CLASS;
    if (!InitCommonControlsEx(&controls)) {
        return -1;
    }

    instance = GetModuleHandleW(NULL);
    ZeroMemory(&windowClass, sizeof(windowClass));
    windowClass.lpfnWndProc = windowProc;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(NULL, IDC_ARROW);
    windowClass.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    windowClass.lpszClassName = WINDOW_CLASS;
    if (RegisterClassW(&windowClass) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return -1;
    }

    g_cancelEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (g_cancelEvent == NULL) {
        return -1;
    }

    choosePosition(console, &x, &y);
    window = CreateWindowW(WINDOW_CLASS, L"Progress",
                           WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
                           x, y, WINDOW_W, WINDOW_H, NULL, NULL, instance, NULL);
    if (window == NULL) {
        cleanup(NULL);
        return -1;
    }

    if (console != NULL) {
        SetLastError(0);
        SetWindowLongPtrW(window, GWLP_HWNDPARENT, (LONG_PTR)console);
        if (GetLastError() != 0) {
            cleanup(window);
            return -1;
        }
        SetWindowPos(window, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }

    g_hwnd = window;
    worker = CreateThread(NULL, 0, runProcess, NULL, 0, NULL);
    if (worker == NULL) {
        cleanup(window);
        return -1;
    }

    ShowWindow(window, SW_SHOW);

    getResult = 0;
    while ((getResult = GetMessageW(&message, NULL, 0, 0)) > 0) {
        if (message.message == WM_KEYDOWN && message.wParam == VK_ESCAPE) {
            SendMessageW(window, WM_CLOSE, 0, 0);
        } else if (!IsDialogMessageW(window, &message)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }

    if (getResult == -1) {
        markCancelled();
    }
    WaitForSingleObject(worker, INFINITE);
    CloseHandle(worker);
    cancelled = isCancelled();
    CloseHandle(g_cancelEvent);
    g_cancelEvent = NULL;
    if (getResult == -1) {
        return -1;
    }
    return cancelled ? 0 : 1;
}
