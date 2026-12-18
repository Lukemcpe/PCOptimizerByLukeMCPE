#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <dwmapi.h>
#include <string>
#include <vector>
#include <thread>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <atomic>
#include <mutex>
#include <cstdlib>
#include <regex>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "dwmapi.lib")

#define ID_TABCTRL         99
#define ID_BTN_EXEC       100

#define ID_CHK_CHROME     101
#define ID_CHK_DISCORD    102
#define ID_CHK_IDEA       103
#define ID_CHK_STEAM      104
#define ID_CHK_PRISM      105
#define ID_CHK_LMSTUDIO   106
#define ID_CHK_MINECRAFT  107
#define ID_CHK_EPIC       108
#define ID_CHK_WHATSAPP   109
#define ID_CHK_TELEGRAM   110

#define ID_CHK_POWER      111
#define ID_CHK_TEMP       112
#define ID_CHK_RESTORE    113
#define ID_CHK_PRELOAD    114
#define ID_CHK_HIBER      116
#define ID_CHK_EXPLORER   117
#define ID_CHK_MOUSE      118

#define ID_LOG_BOX        115

#define ID_SEARCH_EDIT    120
#define ID_SEARCH_BTN     121
#define ID_SEARCH_RES     122
#define ID_INSTALL_EDIT   123
#define ID_INSTALL_BTN    124
#define ID_COMBO_LANG     125

#define ID_BTN_REFRESH_SYS 130

// Пользовательские сообщения для безопасного обновления UI из потоков
#define WM_APP_LOG          (WM_APP + 1)
#define WM_APP_ENABLE_BTN   (WM_APP + 2)
#define WM_APP_SEARCH_DONE  (WM_APP + 3)

struct SearchResultItem {
    std::wstring name;
    std::wstring id;
    std::wstring version;
};

HWND g_hMainWnd = NULL;
HWND hTabCtrl, hLangCombo;
HWND grpApps, grpOpt;
HWND chkChrome, chkDiscord, chkIdea, chkSteam, chkPrism, chkLMStudio, chkMinecraft, chkEpic, chkWhatsApp, chkTelegram;
HWND chkPower, chkTemp, chkRestore, chkPreload, chkHiber, chkExplorer, chkMouse;
HWND hBtnExec, hLogBox;

HWND lblSearch, hSearchEdit, hSearchBtn, hSearchRes, lblInstall, hInstallEdit, hInstallBtn;

HWND grpSysInfo, lblCpuTitle, lblCpuVal, lblGpuTitle, lblGpuVal, lblRamTitle, lblRamVal, lblOsTitle, lblOsVal, lblDiskTitle, lblDiskVal, hBtnRefreshSys;

HFONT hFont = NULL;
HFONT hBoldFont = NULL;
HFONT hMonoFont = NULL;

HBRUSH hBkBrush = NULL;
HBRUSH hCardBrush = NULL;
HBRUSH hEditBrush = NULL;

COLORREF COLOR_BG, COLOR_CARD, COLOR_TEXT, COLOR_SUBTEXT, COLOR_ACCENT, COLOR_EDIT_BG;

std::vector<HMODULE> g_preloadedDLLs;
WINDOWPLACEMENT g_wpPrev = { sizeof(g_wpPrev) };
bool g_bFullscreen = false;
int g_currentLang = 0;
std::atomic<bool> g_isAppRunning{ true };
std::mutex g_logMutex;

struct HardwareSpecs {
    std::wstring cpu;
    std::wstring gpu;
    std::wstring ram;
    std::wstring os;
    std::wstring disk;
};

void SwitchTab(int tabIndex);
void PerformWingetSearch(std::wstring wquery);
void PerformCustomInstall(std::wstring wid);
HardwareSpecs FetchHardwareSpecs();
void UpdateSystemInfoDisplay();

std::string WideToUtf8(const std::wstring& wstr) {
    if (wstr.empty()) return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), (int)wstr.size(), NULL, 0, NULL, NULL);
    if (len <= 0) return "";
    std::string str(len, '\0');
    WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), (int)wstr.size(), &str[0], len, NULL, NULL);
    return str;
}

std::wstring ConvertToWide(const std::string& str) {
    if (str.empty()) return L"";
    auto decode = [&str](UINT codePage, DWORD flags) -> std::wstring {
        int len = MultiByteToWideChar(codePage, flags, str.c_str(), (int)str.size(), NULL, 0);
        if (len <= 0) return L"";
        std::wstring wbuf(len, L'\0');
        MultiByteToWideChar(codePage, flags, str.c_str(), (int)str.size(), &wbuf[0], len);
        return wbuf;
    };

    // Сначала строго пробуем UTF-8 (winget работает в UTF-8)
    std::wstring res = decode(CP_UTF8, MB_ERR_INVALID_CHARS);
    if (!res.empty()) return res;

    res = decode(CP_OEMCP, 0);
    if (!res.empty()) return res;

    return decode(CP_ACP, 0);
}

void ApplyTheme(HWND hwnd) {
    if (hBkBrush) DeleteObject(hBkBrush);
    if (hCardBrush) DeleteObject(hCardBrush);
    if (hEditBrush) DeleteObject(hEditBrush);

    COLOR_BG = RGB(243, 244, 246);
    COLOR_CARD = RGB(255, 255, 255);
    COLOR_TEXT = RGB(31, 41, 55);
    COLOR_SUBTEXT = RGB(75, 85, 99);
    COLOR_ACCENT = RGB(79, 70, 229);
    COLOR_EDIT_BG = RGB(255, 255, 255);

    hBkBrush = CreateSolidBrush(COLOR_BG);
    hCardBrush = CreateSolidBrush(COLOR_CARD);
    hEditBrush = CreateSolidBrush(COLOR_EDIT_BG);

    if (hSearchRes && IsWindow(hSearchRes)) {
        ListView_SetBkColor(hSearchRes, COLOR_EDIT_BG);
        ListView_SetTextBkColor(hSearchRes, COLOR_EDIT_BG);
        ListView_SetTextColor(hSearchRes, COLOR_TEXT);
    }

    if (hwnd && IsWindow(hwnd)) {
        BOOL useDarkMode = FALSE;
        if (FAILED(DwmSetWindowAttribute(hwnd, 20, &useDarkMode, sizeof(useDarkMode)))) {
            DwmSetWindowAttribute(hwnd, 19, &useDarkMode, sizeof(useDarkMode));
        }
        RedrawWindow(hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    }
}

void ToggleFullscreen(HWND hwnd) {
    if (!g_isAppRunning || !IsWindow(hwnd)) return;

    DWORD dwStyle = GetWindowLong(hwnd, GWL_STYLE);
    if (!g_bFullscreen) {
        MONITORINFO mi = { sizeof(mi) };
        if (GetWindowPlacement(hwnd, &g_wpPrev) &&
            GetMonitorInfo(MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY), &mi)) {
            SetWindowLong(hwnd, GWL_STYLE, dwStyle & ~WS_OVERLAPPEDWINDOW);
            SetWindowPos(hwnd, HWND_TOP,
                mi.rcMonitor.left, mi.rcMonitor.top,
                mi.rcMonitor.right - mi.rcMonitor.left,
                mi.rcMonitor.bottom - mi.rcMonitor.top,
                SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
            g_bFullscreen = true;
        }
    } else {
        SetWindowLong(hwnd, GWL_STYLE, dwStyle | WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(hwnd, &g_wpPrev);
        SetWindowPos(hwnd, NULL, 0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
        g_bFullscreen = false;
    }
}

void LogMessage(const std::wstring& msg) {
    if (!g_isAppRunning) return;

    {
        std::lock_guard<std::mutex> lock(g_logMutex);
        std::ofstream logFile("app_log.txt", std::ios::app | std::ios::binary);
        if (logFile.is_open()) {
            std::string utf8 = WideToUtf8(msg + L"\r\n");
            logFile.write(utf8.c_str(), utf8.size());
        }
    }

    if (g_hMainWnd && IsWindow(g_hMainWnd)) {
        std::wstring* pMsg = new std::wstring(msg);
        if (!PostMessage(g_hMainWnd, WM_APP_LOG, 0, (LPARAM)pMsg)) {
            delete pMsg;
        }
    }
}

HardwareSpecs FetchHardwareSpecs() {
    bool isEn = (g_currentLang == 1);
    HardwareSpecs specs;

    HKEY hKey;
    wchar_t cpuName[256] = L"Unknown CPU";
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        DWORD bufSize = sizeof(cpuName) - sizeof(wchar_t);
        RegQueryValueExW(hKey, L"ProcessorNameString", NULL, NULL, (LPBYTE)cpuName, &bufSize);
        cpuName[255] = L'\0';
        RegCloseKey(hKey);
    }
    SYSTEM_INFO sysInfo;
    GetNativeSystemInfo(&sysInfo);
    std::wstringstream cpuSs;
    cpuSs << cpuName << L" (" << sysInfo.dwNumberOfProcessors << (isEn ? L" Threads/Cores)" : L" потоков/ядер)");
    specs.cpu = cpuSs.str();

    DISPLAY_DEVICEW dd = { sizeof(dd) };
    std::wstring gpuName = isEn ? L"Unknown GPU" : L"Неизвестная видеокарта";
    if (EnumDisplayDevicesW(NULL, 0, &dd, 0)) {
        gpuName = dd.DeviceString;
    }
    specs.gpu = gpuName;

    MEMORYSTATUSEX memStatus = { sizeof(memStatus) };
    GlobalMemoryStatusEx(&memStatus);
    double totalGB = (double)memStatus.ullTotalPhys / (1024.0 * 1024.0 * 1024.0);
    double availGB = (double)memStatus.ullAvailPhys / (1024.0 * 1024.0 * 1024.0);
    std::wstringstream ramSs;
    ramSs << std::fixed << std::setprecision(1)
          << (totalGB - availGB) << L" / " << totalGB << L" GB ("
          << memStatus.dwMemoryLoad << L"% " << (isEn ? L"Used)" : L"Использовано)");
    specs.ram = ramSs.str();

    wchar_t buildBuf[64] = L"";
    wchar_t editionBuf[64] = L"";
    wchar_t displayVerBuf[64] = L"";

    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        DWORD bufSize = sizeof(buildBuf) - sizeof(wchar_t);
        RegQueryValueExW(hKey, L"CurrentBuild", NULL, NULL, (LPBYTE)buildBuf, &bufSize);
        buildBuf[63] = L'\0';

        bufSize = sizeof(editionBuf) - sizeof(wchar_t);
        RegQueryValueExW(hKey, L"EditionID", NULL, NULL, (LPBYTE)editionBuf, &bufSize);
        editionBuf[63] = L'\0';

        bufSize = sizeof(displayVerBuf) - sizeof(wchar_t);
        RegQueryValueExW(hKey, L"DisplayVersion", NULL, NULL, (LPBYTE)displayVerBuf, &bufSize);
        displayVerBuf[63] = L'\0';

        if (wcslen(displayVerBuf) == 0) {
            bufSize = sizeof(displayVerBuf) - sizeof(wchar_t);
            RegQueryValueExW(hKey, L"ReleaseId", NULL, NULL, (LPBYTE)displayVerBuf, &bufSize);
            displayVerBuf[63] = L'\0';
        }
        RegCloseKey(hKey);
    }

    int buildNumber = _wtoi(buildBuf);
    std::wstring osName = L"Windows";
    if (buildNumber >= 22000) osName = L"Windows 11";
    else if (buildNumber >= 10240) osName = L"Windows 10";

    std::wstring arch = L"32-bit";
    if (sysInfo.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64) arch = L"64-bit";
    else if (sysInfo.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_ARM64) arch = L"ARM64";

    std::wstringstream osSs;
    osSs << osName << L" " << editionBuf << L" " << displayVerBuf
         << L" (Build " << buildBuf << L") - " << arch;
    specs.os = osSs.str();

    ULARGE_INTEGER freeBytes, totalBytes, totalFreeBytes;
    if (GetDiskFreeSpaceExW(L"C:\\", &freeBytes, &totalBytes, &totalFreeBytes)) {
        double diskFreeGB = (double)totalFreeBytes.QuadPart / (1024.0 * 1024.0 * 1024.0);
        double diskTotalGB = (double)totalBytes.QuadPart / (1024.0 * 1024.0 * 1024.0);
        std::wstringstream diskSs;
        diskSs << std::fixed << std::setprecision(1)
               << (isEn ? L"C:\\ Drive: " : L"Диск C:\\ ") << diskFreeGB << L" GB "
               << (isEn ? L"free of " : L"свободно из ") << diskTotalGB << L" GB";
        specs.disk = diskSs.str();
    } else {
        specs.disk = isEn ? L"N/A" : L"Н/Д";
    }

    return specs;
}

void UpdateSystemInfoDisplay() {
    if (!g_isAppRunning) return;
    HardwareSpecs specs = FetchHardwareSpecs();
    if (IsWindow(lblCpuVal)) SetWindowTextW(lblCpuVal, specs.cpu.c_str());
    if (IsWindow(lblGpuVal)) SetWindowTextW(lblGpuVal, specs.gpu.c_str());
    if (IsWindow(lblRamVal)) SetWindowTextW(lblRamVal, specs.ram.c_str());
    if (IsWindow(lblOsVal)) SetWindowTextW(lblOsVal, specs.os.c_str());
    if (IsWindow(lblDiskVal)) SetWindowTextW(lblDiskVal, specs.disk.c_str());
}

int RunHiddenConsoleCommand(const std::string& cmd, bool logToUI = true, std::string* outOutput = nullptr) {
    if (!g_isAppRunning) return -1;

    // Принудительно включаем UTF-8 в консоли для корректного вывода Winget на Windows 11
    std::string fullCmd = "cmd.exe /c \"chcp 65001 >nul & " + cmd + "\"";
    std::vector<char> cmdBuf(fullCmd.begin(), fullCmd.end());
    cmdBuf.push_back('\0');

    SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };
    HANDLE hReadPipe, hWritePipe;
    if (!CreatePipe(&hReadPipe, &hWritePipe, &sa, 0)) return -1;
    SetHandleInformation(hReadPipe, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOA si = { sizeof(si) };
    PROCESS_INFORMATION pi = { 0 };
    si.dwFlags = STARTF_USESHOWWINDOW | STARTF_USESTDHANDLES;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = hWritePipe;
    si.hStdError = hWritePipe;

    if (!CreateProcessA(NULL, cmdBuf.data(), NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        CloseHandle(hReadPipe);
        CloseHandle(hWritePipe);
        return -1;
    }
    CloseHandle(hWritePipe);

    std::string output;
    char buffer[512];
    DWORD bytesRead;
    while (ReadFile(hReadPipe, buffer, sizeof(buffer) - 1, &bytesRead, NULL) && bytesRead > 0) {
        if (!g_isAppRunning) break;
        buffer[bytesRead] = '\0';
        output += buffer;
    }

    if (g_isAppRunning) {
        WaitForSingleObject(pi.hProcess, INFINITE);
    }

    DWORD exitCode = 0;
    GetExitCodeProcess(pi.hProcess, &exitCode);

    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    CloseHandle(hReadPipe);

    if (outOutput) *outOutput = output;

    if (logToUI && !output.empty() && g_isAppRunning) {
        std::wstring wcontent = ConvertToWide(output);
        if (!wcontent.empty()) LogMessage(wcontent);
    }
    return (int)exitCode;
}

void EnsureWingetInstalled() {
    if (!g_isAppRunning) return;
    bool isEn = (g_currentLang == 1);
    LogMessage(isEn ? L"Checking Winget availability..." : L"Проверка наличия Winget в системе...");

    int checkRes = RunHiddenConsoleCommand("winget --version", false);
    if (checkRes == 0) {
        LogMessage(isEn ? L"Winget is installed and ready." : L"Winget обнаружен и готов к работе.");
        return;
    }

    LogMessage(isEn ? L"Winget is missing. Installing Winget..." : L"Winget не найден. Начинается автоматическая установка Winget...");

    std::string script =
        "powershell -NoProfile -ExecutionPolicy Bypass -Command \""
        "$ProgressPreference = 'SilentlyContinue'; "
        "Invoke-WebRequest -Uri 'https://aka.ms/getwinget' -OutFile '$env:TEMP\\Winget.msixbundle'; "
        "Add-AppxPackage -Path '$env:TEMP\\Winget.msixbundle'; "
        "Remove-Item '$env:TEMP\\Winget.msixbundle' -ErrorAction SilentlyContinue; "
        "\"";

    RunHiddenConsoleCommand(script, true);

    if (RunHiddenConsoleCommand("winget --version", false) == 0) {
        LogMessage(isEn ? L"Winget installed successfully." : L"Winget успешно установлен.");
    } else {
        LogMessage(isEn ? L"Failed to install Winget automatically." : L"Не удалось автоматически установить Winget. Проверьте интернет или Microsoft Store.");
    }
}

void UpdateLanguageUI(HWND hwnd) {
    if (!g_isAppRunning || !IsWindow(hwnd)) return;
    bool isEn = (g_currentLang == 1);

    TCITEM tie = { TCIF_TEXT };
    std::wstring tab0 = isEn ? L"Batch Install" : L"Пакетная установка";
    std::wstring tab1 = isEn ? L"Winget Search" : L"Поиск в Winget";
    std::wstring tab2 = isEn ? L"System Info" : L"О системе";

    tie.pszText = (LPWSTR)tab0.c_str(); TabCtrl_SetItem(hTabCtrl, 0, &tie);
    tie.pszText = (LPWSTR)tab1.c_str(); TabCtrl_SetItem(hTabCtrl, 1, &tie);
    tie.pszText = (LPWSTR)tab2.c_str(); TabCtrl_SetItem(hTabCtrl, 2, &tie);

    SetWindowTextW(grpApps, isEn ? L"Software Installation (Winget)" : L"Установка программ (Winget)");
    SetWindowTextW(grpOpt, isEn ? L"Windows Optimization" : L"Оптимизация Windows");

    SetWindowTextW(chkRestore, isEn ? L"Create System Restore Point" : L"Создать точку восстановления");
    SetWindowTextW(chkPower, isEn ? L"Enable 'Ultimate Performance'" : L"Включить 'Макс. производительность'");
    SetWindowTextW(chkTemp, isEn ? L"Clean Temp, Prefetch & Recycle Bin" : L"Очистить Temp, Prefetch и Корзину");
    SetWindowTextW(chkPreload, isEn ? L"Preload System DLLs" : L"Предзагрузка системных DLL");
    SetWindowTextW(chkHiber, isEn ? L"Disable Hibernation (powercfg /h off)" : L"Отключение гибернации (powercfg /h off)");
    SetWindowTextW(chkExplorer, isEn ? L"Show hidden files & extensions" : L"Отображение скрытых файлов и расширений");
    SetWindowTextW(chkMouse, isEn ? L"Disable pointer precision (1:1)" : L"Отключить повышенную точность (1:1)");

    SetWindowTextW(hBtnExec, isEn ? L"Execute Selected Tasks" : L"Выполнить выбранное");

    SetWindowTextW(lblSearch, isEn ? L"Search packages in Winget repository:" : L"Поиск программ в репозитории Winget:");
    SetWindowTextW(hSearchBtn, isEn ? L"Search" : L"Искать");
    SetWindowTextW(lblInstall, isEn ? L"Package ID:" : L"ID пакета:");
    SetWindowTextW(hInstallBtn, isEn ? L"Install Selected" : L"Установить выбранное");

    SetWindowTextW(grpSysInfo, isEn ? L"System Hardware & OS Overview" : L"Обзор оборудования и ОС");
    SetWindowTextW(lblCpuTitle, isEn ? L"Processor (CPU):" : L"Процессор (ЦП):");
    SetWindowTextW(lblGpuTitle, isEn ? L"Graphics (GPU):" : L"Видеокарта (ГП):");
    SetWindowTextW(lblRamTitle, isEn ? L"Memory (RAM):" : L"Оперативная память (ОЗУ):");
    SetWindowTextW(lblOsTitle, isEn ? L"Operating System:" : L"Операционная система:");
    SetWindowTextW(lblDiskTitle, isEn ? L"Storage (System Disk):" : L"Накопитель (Системный диск):");
    SetWindowTextW(hBtnRefreshSys, isEn ? L"Refresh Hardware Info" : L"Обновить данные");

    LVCOLUMNW lvc = { LVCF_TEXT };
    std::wstring col0 = isEn ? L"Name" : L"Имя"; lvc.pszText = (LPWSTR)col0.c_str(); ListView_SetColumn(hSearchRes, 0, &lvc);
    std::wstring col1 = isEn ? L"Package ID" : L"ID пакета"; lvc.pszText = (LPWSTR)col1.c_str(); ListView_SetColumn(hSearchRes, 1, &lvc);
    std::wstring col2 = isEn ? L"Version" : L"Версия"; lvc.pszText = (LPWSTR)col2.c_str(); ListView_SetColumn(hSearchRes, 2, &lvc);

    UpdateSystemInfoDisplay();
    SwitchTab(TabCtrl_GetCurSel(hTabCtrl));
    RedrawWindow(hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

void UpdateLayout(HWND hwnd, int width, int height) {
    if (!hTabCtrl || !IsWindow(hTabCtrl) || width == 0 || height == 0) return;

    SetWindowPos(hTabCtrl, NULL, 10, 10, width - 20, height - 20, SWP_NOZORDER);
    SetWindowPos(hLangCombo, HWND_TOP, width - 130, 12, 110, 150, SWP_SHOWWINDOW);

    int contentW = width - 40;
    int groupW = (contentW - 10) / 2;
    int groupH = 290;

    SetWindowPos(grpApps, NULL, 20, 45, groupW, groupH, SWP_NOZORDER);
    SetWindowPos(chkChrome, NULL, 30, 70, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkDiscord, NULL, 30, 95, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkIdea, NULL, 30, 120, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkSteam, NULL, 30, 145, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkPrism, NULL, 30, 170, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkLMStudio, NULL, 30, 195, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkMinecraft, NULL, 30, 220, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkEpic, NULL, 30, 245, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkWhatsApp, NULL, 30, 270, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkTelegram, NULL, 30, 295, groupW - 20, 20, SWP_NOZORDER);

    int optX = 20 + groupW + 10;
    SetWindowPos(grpOpt, NULL, optX, 45, groupW, groupH, SWP_NOZORDER);
    SetWindowPos(chkRestore, NULL, optX + 10, 70, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkPower, NULL, optX + 10, 95, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkTemp, NULL, optX + 10, 120, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkPreload, NULL, optX + 10, 145, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkHiber, NULL, optX + 10, 170, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkExplorer, NULL, optX + 10, 195, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkMouse, NULL, optX + 10, 220, groupW - 20, 20, SWP_NOZORDER);

    SetWindowPos(hBtnExec, NULL, 20, 345, contentW, 40, SWP_NOZORDER);

    int logH = height - 395 - 25;
    if (logH < 60) logH = 60;
    SetWindowPos(hLogBox, NULL, 20, 395, contentW, logH, SWP_NOZORDER);

    SetWindowPos(lblSearch, NULL, 20, 45, contentW, 20, SWP_NOZORDER);
    SetWindowPos(hSearchEdit, NULL, 20, 70, contentW - 130, 25, SWP_NOZORDER);
    SetWindowPos(hSearchBtn, NULL, 20 + contentW - 120, 70, 120, 25, SWP_NOZORDER);

    int installY = height - 45;
    SetWindowPos(lblInstall, NULL, 20, installY + 2, 90, 25, SWP_NOZORDER);
    SetWindowPos(hInstallEdit, NULL, 110, installY, contentW - 290, 25, SWP_NOZORDER);
    SetWindowPos(hInstallBtn, NULL, 20 + contentW - 170, installY, 170, 25, SWP_NOZORDER);

    int resH = installY - 105 - 10;
    if (resH < 80) resH = 80;
    SetWindowPos(hSearchRes, NULL, 20, 105, contentW, resH, SWP_NOZORDER);

    SetWindowPos(grpSysInfo, NULL, 20, 45, contentW, height - 75, SWP_NOZORDER);
    int yStart = 80;
    int step = 55;
    SetWindowPos(lblCpuTitle, NULL, 40, yStart, contentW - 60, 20, SWP_NOZORDER);
    SetWindowPos(lblCpuVal, NULL, 40, yStart + 20, contentW - 60, 25, SWP_NOZORDER);

    SetWindowPos(lblGpuTitle, NULL, 40, yStart + step, contentW - 60, 20, SWP_NOZORDER);
    SetWindowPos(lblGpuVal, NULL, 40, yStart + step + 20, contentW - 60, 25, SWP_NOZORDER);

    SetWindowPos(lblRamTitle, NULL, 40, yStart + step * 2, contentW - 60, 20, SWP_NOZORDER);
    SetWindowPos(lblRamVal, NULL, 40, yStart + step * 2 + 20, contentW - 60, 25, SWP_NOZORDER);

    SetWindowPos(lblOsTitle, NULL, 40, yStart + step * 3, contentW - 60, 20, SWP_NOZORDER);
    SetWindowPos(lblOsVal, NULL, 40, yStart + step * 3 + 20, contentW - 60, 25, SWP_NOZORDER);

    SetWindowPos(lblDiskTitle, NULL, 40, yStart + step * 4, contentW - 60, 20, SWP_NOZORDER);
    SetWindowPos(lblDiskVal, NULL, 40, yStart + step * 4 + 20, contentW - 60, 25, SWP_NOZORDER);

    SetWindowPos(hBtnRefreshSys, NULL, 40, yStart + step * 5 + 15, 200, 35, SWP_NOZORDER);
}

void SwitchTab(int tabIndex) {
    if (!g_isAppRunning) return;
    int showTab0 = (tabIndex == 0) ? SW_SHOW : SW_HIDE;
    int showTab1 = (tabIndex == 1) ? SW_SHOW : SW_HIDE;
    int showTab2 = (tabIndex == 2) ? SW_SHOW : SW_HIDE;

    ShowWindow(grpApps, showTab0);
    ShowWindow(chkChrome, showTab0); ShowWindow(chkDiscord, showTab0);
    ShowWindow(chkIdea, showTab0); ShowWindow(chkSteam, showTab0);
    ShowWindow(chkPrism, showTab0); ShowWindow(chkLMStudio, showTab0);
    ShowWindow(chkMinecraft, showTab0); ShowWindow(chkEpic, showTab0);
    ShowWindow(chkWhatsApp, showTab0); ShowWindow(chkTelegram, showTab0);

    ShowWindow(grpOpt, showTab0); ShowWindow(chkRestore, showTab0);
    ShowWindow(chkPower, showTab0); ShowWindow(chkTemp, showTab0);
    ShowWindow(chkPreload, showTab0); ShowWindow(chkHiber, showTab0);
    ShowWindow(chkExplorer, showTab0); ShowWindow(chkMouse, showTab0);

    ShowWindow(hBtnExec, showTab0); ShowWindow(hLogBox, showTab0);

    ShowWindow(lblSearch, showTab1); ShowWindow(hSearchEdit, showTab1);
    ShowWindow(hSearchBtn, showTab1); ShowWindow(hSearchRes, showTab1);
    ShowWindow(lblInstall, showTab1); ShowWindow(hInstallEdit, showTab1);
    ShowWindow(hInstallBtn, showTab1);

    ShowWindow(grpSysInfo, showTab2); ShowWindow(lblCpuTitle, showTab2);
    ShowWindow(lblCpuVal, showTab2); ShowWindow(lblGpuTitle, showTab2);
    ShowWindow(lblGpuVal, showTab2); ShowWindow(lblRamTitle, showTab2);
    ShowWindow(lblRamVal, showTab2); ShowWindow(lblOsTitle, showTab2);
    ShowWindow(lblOsVal, showTab2); ShowWindow(lblDiskTitle, showTab2);
    ShowWindow(lblDiskVal, showTab2); ShowWindow(hBtnRefreshSys, showTab2);

    if (tabIndex == 2) {
        UpdateSystemInfoDisplay();
    }
}

struct TaskOptions {
    bool isEn;
    bool restore, power, temp, preload, hiber, explorer, mouse;
    std::vector<std::pair<std::string, std::wstring>> apps;
};

void ExecuteTasksWorker(TaskOptions opts) {
    bool isEn = opts.isEn;
    LogMessage(isEn ? L"--- Tasks execution started ---" : L"--- Начало выполнения задач ---");

    if (opts.restore && g_isAppRunning) {
        LogMessage(isEn ? L"Creating System Restore Point..." : L"Создание точки восстановления системы...");
        RunHiddenConsoleCommand("powershell -NoProfile -Command \"Enable-ComputerRestore -Drive 'C:\\' -ErrorAction SilentlyContinue\"", false);
        std::string cmd = "powershell -NoProfile -Command \"Checkpoint-Computer -Description 'PC Setup Optimizer' -RestorePointType 'MODIFY_SETTINGS'\"";
        int res = RunHiddenConsoleCommand(cmd, true);
        if (res == 0) LogMessage(isEn ? L"Restore Point created successfully." : L"Точка восстановления создана.");
        else LogMessage(isEn ? L"Error creating Restore Point." : L"Ошибка создания точки восстановления.");
    }

    for (const auto& app : opts.apps) {
        if (!g_isAppRunning) break;
        LogMessage((isEn ? L"Installing: " : L"Установка: ") + app.second + L"...");
        std::string cmd = "winget install --id " + app.first + " -e --silent --disable-interactivity --accept-package-agreements --accept-source-agreements";
        int res = RunHiddenConsoleCommand(cmd, true);
        if (res == 0) LogMessage(app.second + (isEn ? L" installed successfully." : L" успешно установлена."));
        else LogMessage((isEn ? L"Error installing " : L"Ошибка установки ") + app.second);
    }

    if (opts.power && g_isAppRunning) {
        LogMessage(isEn ? L"Activating Ultimate Performance mode..." : L"Активация режима Максимальной производительности...");
        std::string dupOut;
        // В Windows 11 Ultimate Performance сначала нужно разблокировать/продублировать
        RunHiddenConsoleCommand("powercfg -duplicatescheme e9a42b02-d5df-448d-aa00-03f14749eb61", false, &dupOut);
        std::regex guidRegex("[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}");
        std::smatch match;
        int res = -1;
        if (std::regex_search(dupOut, match, guidRegex)) {
            res = RunHiddenConsoleCommand("powercfg /setactive " + match.str(), true);
        } else {
            // Фолбэк на High Performance, если Ultimate не поддерживается (например, Modern Standby)
            res = RunHiddenConsoleCommand("powercfg /setactive 8c5e7fda-e8bf-4a96-9a85-a6e23a8c635c", true);
        }
        if (res == 0) LogMessage(isEn ? L"Power plan changed." : L"План электропитания изменен.");
        else LogMessage(isEn ? L"Error changing power plan." : L"Ошибка изменения плана электропитания.");
    }

    if (opts.temp && g_isAppRunning) {
        LogMessage(isEn ? L"Cleaning Temp, Prefetch, and Recycle Bin..." : L"Очистка Temp, Prefetch и Корзины...");
        RunHiddenConsoleCommand("del /f /s /q \"%temp%\\*.*\" >nul 2>&1", false);
        RunHiddenConsoleCommand("del /f /s /q C:\\Windows\\Temp\\*.* >nul 2>&1", false);
        RunHiddenConsoleCommand("del /q /f /s C:\\Windows\\Prefetch\\* >nul 2>&1", false);
        RunHiddenConsoleCommand("powershell -NoProfile -Command \"Clear-RecycleBin -Force -ErrorAction SilentlyContinue\"", false);
        LogMessage(isEn ? L"Temp files, Prefetch, and Recycle Bin cleaned." : L"Временные файлы, Prefetch и Корзина очищены.");
    }

    if (opts.preload && g_isAppRunning) {
        LogMessage(isEn ? L"Preloading system DLLs into cache..." : L"Предзагрузка системных DLL в кэш...");
        std::vector<std::wstring> dlls = { L"shell32.dll", L"ole32.dll", L"shlwapi.dll", L"comctl32.dll", L"advapi32.dll", L"gdi32.dll", L"user32.dll", L"setupapi.dll", L"dwmapi.dll" };
        int count = 0;
        for (const auto& dll : dlls) {
            if (!g_isAppRunning) break;
            HMODULE hMod = LoadLibraryW(dll.c_str());
            if (hMod) { g_preloadedDLLs.push_back(hMod); count++; }
        }
        LogMessage((isEn ? L"Successfully preloaded system DLLs: " : L"Успешно предзагружено системных DLL: ") + std::to_wstring(count));
    }

    if (opts.hiber && g_isAppRunning) {
        LogMessage(isEn ? L"Disabling Hibernation..." : L"Отключение гибернации...");
        int res = RunHiddenConsoleCommand("powercfg /h off", true);
        if (res == 0) LogMessage(isEn ? L"Hibernation disabled successfully." : L"Гибернация отключена.");
        else LogMessage(isEn ? L"Error disabling Hibernation." : L"Ошибка отключения гибернации.");
    }

    if (opts.explorer && g_isAppRunning) {
        LogMessage(isEn ? L"Enabling hidden files and file extensions..." : L"Включение показа скрытых файлов и расширений...");
        HKEY hKey;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", 0, KEY_SET_VALUE, &hKey) == ERROR_SUCCESS) {
            DWORD hideExt = 0, hidden = 1;
            RegSetValueExW(hKey, L"HideFileExt", 0, REG_DWORD, (BYTE*)&hideExt, sizeof(hideExt));
            RegSetValueExW(hKey, L"Hidden", 0, REG_DWORD, (BYTE*)&hidden, sizeof(hidden));
            RegCloseKey(hKey);
            SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
            LogMessage(isEn ? L"Explorer settings updated." : L"Настройки Проводника обновлены.");
        } else {
            LogMessage(isEn ? L"Error updating Explorer settings." : L"Ошибка обновления настроек Проводника.");
        }
    }

    if (opts.mouse && g_isAppRunning) {
        LogMessage(isEn ? L"Disabling pointer precision (1:1 input)..." : L"Отключение повышенной точности указателя (1:1)...");
        int mouseParams[3] = { 0, 0, 0 };
        SystemParametersInfoA(SPI_SETMOUSE, 0, mouseParams, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
        HKEY hKey;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Control Panel\\Mouse", 0, KEY_SET_VALUE, &hKey) == ERROR_SUCCESS) {
            const char* val = "0";
            RegSetValueExA(hKey, "MouseSpeed", 0, REG_SZ, (BYTE*)val, (DWORD)strlen(val) + 1);
            RegSetValueExA(hKey, "MouseThreshold1", 0, REG_SZ, (BYTE*)val, (DWORD)strlen(val) + 1);
            RegSetValueExA(hKey, "MouseThreshold2", 0, REG_SZ, (BYTE*)val, (DWORD)strlen(val) + 1);
            RegCloseKey(hKey);
        }
        LogMessage(isEn ? L"Pointer precision disabled." : L"Повышенная точность указателя отключена.");
    }

    LogMessage(isEn ? L"--- All tasks completed ---" : L"--- Все задачи завершены ---");
    if (g_hMainWnd && IsWindow(g_hMainWnd)) {
        PostMessage(g_hMainWnd, WM_APP_ENABLE_BTN, ID_BTN_EXEC, TRUE);
    }
}

void PerformWingetSearch(std::wstring wquery) {
    if (!g_isAppRunning) return;

    auto* results = new std::vector<SearchResultItem>();

    if (!wquery.empty()) {
        std::string query = WideToUtf8(wquery);
        std::string cmd = "winget search \"" + query + "\" --disable-interactivity --accept-source-agreements";
        std::string content;
        RunHiddenConsoleCommand(cmd, false, &content);

        if (g_isAppRunning) {
            std::wstring resStr = ConvertToWide(content);
            if (!resStr.empty()) {
                std::wstringstream ss(resStr);
                std::wstring line;
                bool headerFound = false;

                while (std::getline(ss, line) && g_isAppRunning) {
                    // Убираем возможные спиннеры winget через \r
                    size_t crPos = line.rfind(L'\r');
                    if (crPos != std::wstring::npos && crPos + 1 < line.size()) {
                        line = line.substr(crPos + 1);
                    }
                    if (!line.empty() && line.back() == L'\r') line.pop_back();
                    if (line.empty()) continue;

                    if (!headerFound) {
                        if (line.find(L"---") != std::wstring::npos || line.find(L"─") != std::wstring::npos || line.find(L"—") != std::wstring::npos) {
                            headerFound = true;
                        }
                        continue;
                    }

                    std::vector<std::wstring> parts;
                    std::wstring current;
                    int spaceCount = 0;
                    for (size_t i = 0; i < line.size(); ++i) {
                        wchar_t ch = line[i];
                        if (ch == L' ') spaceCount++;
                        else {
                            if (spaceCount >= 2) {
                                if (!current.empty()) { parts.push_back(current); current.clear(); }
                            } else if (spaceCount == 1) {
                                current += L' ';
                            }
                            spaceCount = 0;
                            current += ch;
                        }
                    }
                    if (!current.empty()) parts.push_back(current);

                    if (parts.size() >= 2) {
                        SearchResultItem item;
                        item.name = parts[0];
                        item.id = parts[1];
                        item.version = (parts.size() >= 3) ? parts[2] : L"";
                        results->push_back(item);
                    }
                }
            }
        }
    }

    if (g_hMainWnd && IsWindow(g_hMainWnd)) {
        if (!PostMessage(g_hMainWnd, WM_APP_SEARCH_DONE, 0, (LPARAM)results)) {
            delete results;
        }
        PostMessage(g_hMainWnd, WM_APP_ENABLE_BTN, ID_SEARCH_BTN, TRUE);
    } else {
        delete results;
    }
}

void PerformCustomInstall(std::wstring wid) {
    if (!g_isAppRunning) return;
    bool isEn = (g_currentLang == 1);

    if (wid.empty()) {
        LogMessage(isEn ? L"Package ID is empty." : L"ID пакета пуст.");
        if (g_hMainWnd && IsWindow(g_hMainWnd)) PostMessage(g_hMainWnd, WM_APP_ENABLE_BTN, ID_INSTALL_BTN, TRUE);
        return;
    }

    std::string idStr = WideToUtf8(wid);
    LogMessage((isEn ? L"Installation started for ID: " : L"Начата установка по ID: ") + wid);

    std::string cmd = "winget install --id " + idStr + " -e --silent --disable-interactivity --accept-package-agreements --accept-source-agreements";
    int res = RunHiddenConsoleCommand(cmd, true);

    if (!g_isAppRunning) return;

    if (res == 0) {
        LogMessage((isEn ? L"Package " : L"Пакет ") + wid + (isEn ? L" installed successfully." : L" успешно установлен."));
        MessageBoxW(NULL, (isEn ? L"Package " + wid + L" installed successfully!" : L"Пакет " + wid + L" успешно установлен!").c_str(), isEn ? L"Success" : L"Успех", MB_OK | MB_ICONINFORMATION);
    } else {
        LogMessage((isEn ? L"Error installing " : L"Ошибка установки ") + wid);
        MessageBoxW(NULL, (isEn ? L"Error installing package " + wid : L"Ошибка установки пакета " + wid).c_str(), isEn ? L"Error" : L"Ошибка", MB_OK | MB_ICONERROR);
    }

    if (g_hMainWnd && IsWindow(g_hMainWnd)) {
        PostMessage(g_hMainWnd, WM_APP_ENABLE_BTN, ID_INSTALL_BTN, TRUE);
    }
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
    case WM_CREATE: {
        g_hMainWnd = hwnd;
        ApplyTheme(NULL);

        hFont = CreateFontW(16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
        hBoldFont = CreateFontW(16, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
        hMonoFont = CreateFontW(14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");

        hTabCtrl = CreateWindowW(WC_TABCONTROLW, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN, 10, 10, 600, 570, hwnd, (HMENU)ID_TABCTRL, NULL, NULL);

        TCITEMW tie = { TCIF_TEXT };
        tie.pszText = (LPWSTR)L"Пакетная установка"; TabCtrl_InsertItem(hTabCtrl, 0, &tie);
        tie.pszText = (LPWSTR)L"Поиск в Winget"; TabCtrl_InsertItem(hTabCtrl, 1, &tie);
        tie.pszText = (LPWSTR)L"О системе"; TabCtrl_InsertItem(hTabCtrl, 2, &tie);

        hLangCombo = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL, 480, 12, 110, 150, hwnd, (HMENU)ID_COMBO_LANG, NULL, NULL);
        SendMessageW(hLangCombo, CB_ADDSTRING, 0, (LPARAM)L"Русский");
        SendMessageW(hLangCombo, CB_ADDSTRING, 0, (LPARAM)L"English");
        SendMessageW(hLangCombo, CB_SETCURSEL, 0, 0);

        grpApps = CreateWindowW(L"BUTTON", L"Установка программ (Winget)", WS_CHILD | BS_GROUPBOX, 20, 45, 270, 290, hwnd, NULL, NULL, NULL);
        chkChrome = CreateWindowW(L"BUTTON", L"Google Chrome", WS_CHILD | BS_AUTOCHECKBOX, 30, 70, 240, 20, hwnd, (HMENU)ID_CHK_CHROME, NULL, NULL);
        chkDiscord = CreateWindowW(L"BUTTON", L"Discord", WS_CHILD | BS_AUTOCHECKBOX, 30, 95, 240, 20, hwnd, (HMENU)ID_CHK_DISCORD, NULL, NULL);
        chkIdea = CreateWindowW(L"BUTTON", L"IntelliJ IDEA", WS_CHILD | BS_AUTOCHECKBOX, 30, 120, 240, 20, hwnd, (HMENU)ID_CHK_IDEA, NULL, NULL);
        chkSteam = CreateWindowW(L"BUTTON", L"Steam", WS_CHILD | BS_AUTOCHECKBOX, 30, 145, 240, 20, hwnd, (HMENU)ID_CHK_STEAM, NULL, NULL);
        chkPrism = CreateWindowW(L"BUTTON", L"Prism Launcher", WS_CHILD | BS_AUTOCHECKBOX, 30, 170, 240, 20, hwnd, (HMENU)ID_CHK_PRISM, NULL, NULL);
        chkLMStudio = CreateWindowW(L"BUTTON", L"LM Studio", WS_CHILD | BS_AUTOCHECKBOX, 30, 195, 240, 20, hwnd, (HMENU)ID_CHK_LMSTUDIO, NULL, NULL);
        chkMinecraft = CreateWindowW(L"BUTTON", L"Minecraft Launcher", WS_CHILD | BS_AUTOCHECKBOX, 30, 220, 240, 20, hwnd, (HMENU)ID_CHK_MINECRAFT, NULL, NULL);
        chkEpic = CreateWindowW(L"BUTTON", L"Epic Games Launcher", WS_CHILD | BS_AUTOCHECKBOX, 30, 245, 240, 20, hwnd, (HMENU)ID_CHK_EPIC, NULL, NULL);
        chkWhatsApp = CreateWindowW(L"BUTTON", L"WhatsApp", WS_CHILD | BS_AUTOCHECKBOX, 30, 270, 240, 20, hwnd, (HMENU)ID_CHK_WHATSAPP, NULL, NULL);
        chkTelegram = CreateWindowW(L"BUTTON", L"Telegram Desktop", WS_CHILD | BS_AUTOCHECKBOX, 30, 295, 240, 20, hwnd, (HMENU)ID_CHK_TELEGRAM, NULL, NULL);

        grpOpt = CreateWindowW(L"BUTTON", L"Оптимизация Windows", WS_CHILD | BS_GROUPBOX, 300, 45, 280, 290, hwnd, NULL, NULL, NULL);
        chkRestore = CreateWindowW(L"BUTTON", L"Создать точку восстановления", WS_CHILD | BS_AUTOCHECKBOX, 310, 70, 260, 20, hwnd, (HMENU)ID_CHK_RESTORE, NULL, NULL);
        SendMessageW(chkRestore, BM_SETCHECK, BST_CHECKED, 0);

        chkPower = CreateWindowW(L"BUTTON", L"Включить 'Макс. производительность'", WS_CHILD | BS_AUTOCHECKBOX, 310, 95, 260, 20, hwnd, (HMENU)ID_CHK_POWER, NULL, NULL);
        chkTemp = CreateWindowW(L"BUTTON", L"Очистить Temp, Prefetch и Корзину", WS_CHILD | BS_AUTOCHECKBOX, 310, 120, 260, 20, hwnd, (HMENU)ID_CHK_TEMP, NULL, NULL);
        chkPreload = CreateWindowW(L"BUTTON", L"Предзагрузка системных DLL", WS_CHILD | BS_AUTOCHECKBOX, 310, 145, 260, 20, hwnd, (HMENU)ID_CHK_PRELOAD, NULL, NULL);
        chkHiber = CreateWindowW(L"BUTTON", L"Отключение гибернации (powercfg /h off)", WS_CHILD | BS_AUTOCHECKBOX, 310, 170, 260, 20, hwnd, (HMENU)ID_CHK_HIBER, NULL, NULL);
        chkExplorer = CreateWindowW(L"BUTTON", L"Отображение скрытых файлов и расширений", WS_CHILD | BS_AUTOCHECKBOX, 310, 195, 260, 20, hwnd, (HMENU)ID_CHK_EXPLORER, NULL, NULL);
        chkMouse = CreateWindowW(L"BUTTON", L"Отключить повышенную точность (1:1)", WS_CHILD | BS_AUTOCHECKBOX, 310, 220, 260, 20, hwnd, (HMENU)ID_CHK_MOUSE, NULL, NULL);

        hBtnExec = CreateWindowW(L"BUTTON", L"Выполнить выбранное", WS_TABSTOP | WS_CHILD | BS_DEFPUSHBUTTON, 20, 345, 560, 40, hwnd, (HMENU)ID_BTN_EXEC, NULL, NULL);
        hLogBox = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY, 20, 395, 560, 150, hwnd, (HMENU)ID_LOG_BOX, NULL, NULL);

        lblSearch = CreateWindowW(L"STATIC", L"Поиск программ в репозитории Winget:", WS_CHILD, 20, 45, 560, 20, hwnd, NULL, NULL, NULL);
        hSearchEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL, 20, 70, 430, 25, hwnd, (HMENU)ID_SEARCH_EDIT, NULL, NULL);
        hSearchBtn = CreateWindowW(L"BUTTON", L"Искать", WS_CHILD | BS_PUSHBUTTON, 460, 70, 120, 25, hwnd, (HMENU)ID_SEARCH_BTN, NULL, NULL);

        hSearchRes = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"", WS_CHILD | LVS_REPORT | LVS_SINGLESEL | WS_VSCROLL | WS_HSCROLL, 20, 105, 560, 370, hwnd, (HMENU)ID_SEARCH_RES, NULL, NULL);
        ListView_SetExtendedListViewStyle(hSearchRes, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);

        LVCOLUMNW lvc = { LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM };
        lvc.iSubItem = 0; lvc.cx = 240; lvc.pszText = (LPWSTR)L"Имя"; ListView_InsertColumn(hSearchRes, 0, &lvc);
        lvc.iSubItem = 1; lvc.cx = 200; lvc.pszText = (LPWSTR)L"ID пакета"; ListView_InsertColumn(hSearchRes, 1, &lvc);
        lvc.iSubItem = 2; lvc.cx = 100; lvc.pszText = (LPWSTR)L"Версия"; ListView_InsertColumn(hSearchRes, 2, &lvc);

        lblInstall = CreateWindowW(L"STATIC", L"ID пакета:", WS_CHILD, 20, 490, 90, 25, hwnd, NULL, NULL, NULL);
        hInstallEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL, 110, 488, 300, 25, hwnd, (HMENU)ID_INSTALL_EDIT, NULL, NULL);
        hInstallBtn = CreateWindowW(L"BUTTON", L"Установить выбранное", WS_CHILD | BS_PUSHBUTTON, 420, 488, 160, 25, hwnd, (HMENU)ID_INSTALL_BTN, NULL, NULL);

        grpSysInfo = CreateWindowW(L"BUTTON", L"Обзор оборудования и ОС", WS_CHILD | BS_GROUPBOX, 20, 45, 560, 480, hwnd, NULL, NULL, NULL);

        lblCpuTitle = CreateWindowW(L"STATIC", L"Процессор (ЦП):", WS_CHILD, 40, 80, 500, 20, hwnd, NULL, NULL, NULL);
        lblCpuVal = CreateWindowW(L"STATIC", L"Загрузка...", WS_CHILD, 40, 100, 500, 25, hwnd, NULL, NULL, NULL);

        lblGpuTitle = CreateWindowW(L"STATIC", L"Видеокарта (ГП):", WS_CHILD, 40, 135, 500, 20, hwnd, NULL, NULL, NULL);
        lblGpuVal = CreateWindowW(L"STATIC", L"Загрузка...", WS_CHILD, 40, 155, 500, 25, hwnd, NULL, NULL, NULL);

        lblRamTitle = CreateWindowW(L"STATIC", L"Оперативная память (ОЗУ):", WS_CHILD, 40, 190, 500, 20, hwnd, NULL, NULL, NULL);
        lblRamVal = CreateWindowW(L"STATIC", L"Загрузка...", WS_CHILD, 40, 210, 500, 25, hwnd, NULL, NULL, NULL);

        lblOsTitle = CreateWindowW(L"STATIC", L"Операционная система:", WS_CHILD, 40, 245, 500, 20, hwnd, NULL, NULL, NULL);
        lblOsVal = CreateWindowW(L"STATIC", L"Загрузка...", WS_CHILD, 40, 265, 500, 25, hwnd, NULL, NULL, NULL);

        lblDiskTitle = CreateWindowW(L"STATIC", L"Накопитель (Системный диск):", WS_CHILD, 40, 300, 500, 20, hwnd, NULL, NULL, NULL);
        lblDiskVal = CreateWindowW(L"STATIC", L"Загрузка...", WS_CHILD, 40, 320, 500, 25, hwnd, NULL, NULL, NULL);

        hBtnRefreshSys = CreateWindowW(L"BUTTON", L"Обновить данные", WS_CHILD | BS_PUSHBUTTON, 40, 360, 200, 35, hwnd, (HMENU)ID_BTN_REFRESH_SYS, NULL, NULL);

        EnumChildWindows(hwnd, [](HWND child, LPARAM font) -> BOOL {
            SendMessageW(child, WM_SETFONT, font, TRUE);
            return TRUE;
        }, (LPARAM)hFont);

        SendMessageW(lblCpuVal, WM_SETFONT, (WPARAM)hBoldFont, TRUE);
        SendMessageW(lblGpuVal, WM_SETFONT, (WPARAM)hBoldFont, TRUE);
        SendMessageW(lblRamVal, WM_SETFONT, (WPARAM)hBoldFont, TRUE);
        SendMessageW(lblOsVal, WM_SETFONT, (WPARAM)hBoldFont, TRUE);
        SendMessageW(lblDiskVal, WM_SETFONT, (WPARAM)hBoldFont, TRUE);
        SendMessageW(hLogBox, WM_SETFONT, (WPARAM)hMonoFont, TRUE);

        SwitchTab(0);
        LogMessage(L"Система готова. Нажмите F11 или Alt+Enter для полноэкранного режима.");

        ApplyTheme(hwnd);
        std::thread(EnsureWingetInstalled).detach();
    }
    break;

    case WM_APP_LOG: {
        std::wstring* pMsg = reinterpret_cast<std::wstring*>(lParam);
        if (pMsg) {
            if (hLogBox && IsWindow(hLogBox)) {
                int len = GetWindowTextLengthW(hLogBox);
                SendMessageW(hLogBox, EM_SETSEL, (WPARAM)len, (LPARAM)len);
                SendMessageW(hLogBox, EM_REPLACESEL, 0, (LPARAM)(*pMsg + L"\r\n").c_str());
            }
            delete pMsg;
        }
        return 0;
    }

    case WM_APP_ENABLE_BTN: {
        HWND hBtn = GetDlgItem(hwnd, (int)wParam);
        if (hBtn && IsWindow(hBtn)) EnableWindow(hBtn, (BOOL)lParam);
        return 0;
    }

    case WM_APP_SEARCH_DONE: {
        auto* results = reinterpret_cast<std::vector<SearchResultItem>*>(lParam);
        if (results) {
            if (hSearchRes && IsWindow(hSearchRes)) {
                ListView_DeleteAllItems(hSearchRes);
                for (size_t i = 0; i < results->size(); ++i) {
                    const auto& item = (*results)[i];
                    LVITEMW lvi = { LVIF_TEXT };
                    lvi.iItem = (int)i;
                    lvi.pszText = (LPWSTR)item.name.c_str();
                    ListView_InsertItem(hSearchRes, &lvi);
                    ListView_SetItemText(hSearchRes, (int)i, 1, (LPWSTR)item.id.c_str());
                    ListView_SetItemText(hSearchRes, (int)i, 2, (LPWSTR)item.version.c_str());
                }
                ListView_SetColumnWidth(hSearchRes, 0, LVSCW_AUTOSIZE_USEHEADER);
                ListView_SetColumnWidth(hSearchRes, 1, LVSCW_AUTOSIZE_USEHEADER);
                ListView_SetColumnWidth(hSearchRes, 2, LVSCW_AUTOSIZE_USEHEADER);
            }
            delete results;
        }
        return 0;
    }

    case WM_CTLCOLORSTATIC: {
        HDC hdcStatic = (HDC)wParam;
        HWND hChild = (HWND)lParam;
        SetBkMode(hdcStatic, TRANSPARENT);

        wchar_t className[64];
        GetClassNameW(hChild, className, 64);

        if (wcscmp(className, L"Edit") == 0) {
            SetBkColor(hdcStatic, COLOR_EDIT_BG);
            SetTextColor(hdcStatic, COLOR_TEXT);
            return (INT_PTR)hEditBrush;
        }

        if (hChild == lblCpuVal || hChild == lblGpuVal || hChild == lblRamVal || hChild == lblOsVal || hChild == lblDiskVal) {
            SetTextColor(hdcStatic, COLOR_ACCENT);
        } else if (hChild == lblCpuTitle || hChild == lblGpuTitle || hChild == lblRamTitle || hChild == lblOsTitle || hChild == lblDiskTitle || hChild == lblSearch || hChild == lblInstall) {
            SetTextColor(hdcStatic, COLOR_SUBTEXT);
        } else {
            SetTextColor(hdcStatic, COLOR_TEXT);
        }
        return (INT_PTR)hBkBrush;
    }

    case WM_CTLCOLOREDIT: {
        HDC hdcEdit = (HDC)wParam;
        SetBkMode(hdcEdit, TRANSPARENT);
        SetBkColor(hdcEdit, COLOR_EDIT_BG);
        SetTextColor(hdcEdit, COLOR_TEXT);
        return (INT_PTR)hEditBrush;
    }

    case WM_CTLCOLORBTN: {
        HDC hdcBtn = (HDC)wParam;
        SetBkMode(hdcBtn, TRANSPARENT);
        SetTextColor(hdcBtn, COLOR_TEXT);
        return (INT_PTR)hBkBrush;
    }

    case WM_SIZE: {
        UpdateLayout(hwnd, LOWORD(lParam), HIWORD(lParam));
        break;
    }

    case WM_SYSKEYDOWN:
        if (wParam == VK_RETURN && (lParam & (1 << 29))) {
            ToggleFullscreen(hwnd);
        }
        break;

    case WM_NOTIFY: {
        LPNMHDR pnmh = (LPNMHDR)lParam;
        if (pnmh->idFrom == ID_TABCTRL && pnmh->code == TCN_SELCHANGE) {
            SwitchTab(TabCtrl_GetCurSel(hTabCtrl));
        } else if (pnmh->idFrom == ID_SEARCH_RES) {
            if (pnmh->code == NM_CLICK || pnmh->code == LVN_ITEMCHANGED) {
                LPNMLISTVIEW pItem = (LPNMLISTVIEW)lParam;
                int itemIdx = -1;
                if (pnmh->code == LVN_ITEMCHANGED && (pItem->uChanged & LVIF_STATE)) itemIdx = pItem->iItem;
                else if (pnmh->code == NM_CLICK) itemIdx = pItem->iItem;
                if (itemIdx != -1) {
                    wchar_t idBuf[256] = { 0 };
                    ListView_GetItemText(hSearchRes, itemIdx, 1, idBuf, 256);
                    if (wcslen(idBuf) > 0) SetWindowTextW(hInstallEdit, idBuf);
                }
            } else if (pnmh->code == NM_DBLCLK) {
                LPNMITEMACTIVATE pItemAct = (LPNMITEMACTIVATE)lParam;
                if (pItemAct->iItem != -1) {
                    wchar_t idBuf[256] = { 0 };
                    ListView_GetItemText(hSearchRes, pItemAct->iItem, 1, idBuf, 256);
                    if (wcslen(idBuf) > 0) {
                        SetWindowTextW(hInstallEdit, idBuf);
                        EnableWindow(hInstallBtn, FALSE);
                        std::thread(PerformCustomInstall, std::wstring(idBuf)).detach();
                    }
                }
            }
        }
        break;
    }

    case WM_COMMAND:
        if (LOWORD(wParam) == ID_COMBO_LANG && HIWORD(wParam) == CBN_SELCHANGE) {
            int sel = (int)SendMessageW(hLangCombo, CB_GETCURSEL, 0, 0);
            if (sel != CB_ERR && sel != g_currentLang) {
                g_currentLang = sel;
                UpdateLanguageUI(hwnd);
            }
        } else if (LOWORD(wParam) == ID_BTN_EXEC) {
            EnableWindow(hBtnExec, FALSE);
            TaskOptions opts;
            opts.isEn = (g_currentLang == 1);
            opts.restore  = (SendMessageW(chkRestore, BM_GETCHECK, 0, 0) == BST_CHECKED);
            opts.power    = (SendMessageW(chkPower, BM_GETCHECK, 0, 0) == BST_CHECKED);
            opts.temp     = (SendMessageW(chkTemp, BM_GETCHECK, 0, 0) == BST_CHECKED);
            opts.preload  = (SendMessageW(chkPreload, BM_GETCHECK, 0, 0) == BST_CHECKED);
            opts.hiber    = (SendMessageW(chkHiber, BM_GETCHECK, 0, 0) == BST_CHECKED);
            opts.explorer = (SendMessageW(chkExplorer, BM_GETCHECK, 0, 0) == BST_CHECKED);
            opts.mouse    = (SendMessageW(chkMouse, BM_GETCHECK, 0, 0) == BST_CHECKED);

            auto addApp = [&](HWND chk, const std::string& id, const std::wstring& name) {
                if (SendMessageW(chk, BM_GETCHECK, 0, 0) == BST_CHECKED) opts.apps.push_back({ id, name });
            };
            addApp(chkChrome,    "Google.Chrome",                  L"Google Chrome");
            addApp(chkDiscord,   "Discord.Discord",                L"Discord");
            addApp(chkIdea,      "JetBrains.IntelliJIDEA.Community", L"IntelliJ IDEA");
            addApp(chkSteam,     "Valve.Steam",                    L"Steam");
            addApp(chkPrism,     "PrismLauncher.PrismLauncher",    L"Prism Launcher");
            addApp(chkLMStudio,  "LMStudio.LMStudio",              L"LM Studio");
            addApp(chkMinecraft, "Mojang.MinecraftLauncher",       L"Minecraft Launcher");
            addApp(chkEpic,      "EpicGames.EpicGamesLauncher",    L"Epic Games Launcher");
            addApp(chkWhatsApp,  "9NKSQGP7F2NH",                   L"WhatsApp");
            addApp(chkTelegram,  "Telegram.TelegramDesktop",       L"Telegram Desktop");

            std::thread(ExecuteTasksWorker, opts).detach();
        } else if (LOWORD(wParam) == ID_SEARCH_BTN) {
            wchar_t queryBuf[256] = { 0 };
            GetWindowTextW(hSearchEdit, queryBuf, 256);
            EnableWindow(hSearchBtn, FALSE);
            std::thread(PerformWingetSearch, std::wstring(queryBuf)).detach();
        } else if (LOWORD(wParam) == ID_INSTALL_BTN) {
            wchar_t idBuf[256] = { 0 };
            GetWindowTextW(hInstallEdit, idBuf, 256);
            EnableWindow(hInstallBtn, FALSE);
            std::thread(PerformCustomInstall, std::wstring(idBuf)).detach();
        } else if (LOWORD(wParam) == ID_BTN_REFRESH_SYS) {
            UpdateSystemInfoDisplay();
        }
        break;

    case WM_ERASEBKGND: {
        HDC hdc = (HDC)wParam;
        RECT rc;
        GetClientRect(hwnd, &rc);
        FillRect(hdc, &rc, hBkBrush);
        return 1;
    }

    case WM_DESTROY:
        g_isAppRunning = false;
        if (hFont) DeleteObject(hFont);
        if (hBoldFont) DeleteObject(hBoldFont);
        if (hMonoFont) DeleteObject(hMonoFont);
        if (hBkBrush) DeleteObject(hBkBrush);
        if (hCardBrush) DeleteObject(hCardBrush);
        if (hEditBrush) DeleteObject(hEditBrush);
        for (HMODULE hMod : g_preloadedDLLs) {
            if (hMod) FreeLibrary(hMod);
        }
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR pCmdLine, int nCmdShow) {
    if (!IsUserAnAdmin()) {
        wchar_t szPath[MAX_PATH];
        GetModuleFileNameW(NULL, szPath, MAX_PATH);

        SHELLEXECUTEINFOW sei = { sizeof(sei) };
        sei.lpVerb = L"runas";
        sei.lpFile = szPath;
        sei.nShow = SW_NORMAL;

        if (ShellExecuteExW(&sei)) return 0;
        MessageBoxW(NULL, L"Для работы программы требуются права администратора!", L"Ошибка прав", MB_OK | MB_ICONERROR);
        return 0;
    }

    INITCOMMONCONTROLSEX icex = { sizeof(icex), ICC_TAB_CLASSES | ICC_LISTVIEW_CLASSES };
    InitCommonControlsEx(&icex);

    const wchar_t CLASS_NAME[] = L"OptimizerClass";
    WNDCLASSW wc = {};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hbrBackground = NULL;
    wc.hIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(1));
    if (!wc.hIcon) wc.hIcon = LoadIconW(NULL, IDI_APPLICATION);

    if (!RegisterClassW(&wc)) return 0;

    HWND hwnd = CreateWindowExW(
        0, CLASS_NAME, L"PC Setup & Optimizer (C++)",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 640, 630,
        NULL, NULL, hInstance, NULL
    );

    if (!hwnd) return 0;

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg = {};
    while (GetMessageW(&msg, NULL, 0, 0)) {
        if (msg.message == WM_KEYDOWN) {
            if (msg.wParam == VK_F11) {
                ToggleFullscreen(hwnd);
                continue;
            }
            if (msg.wParam == VK_RETURN) {
                HWND hFocus = GetFocus();
                if (hFocus == hSearchEdit && IsWindowEnabled(hSearchBtn)) {
                    wchar_t queryBuf[256] = { 0 };
                    GetWindowTextW(hSearchEdit, queryBuf, 256);
                    EnableWindow(hSearchBtn, FALSE);
                    std::thread(PerformWingetSearch, std::wstring(queryBuf)).detach();
                    continue;
                } else if (hFocus == hInstallEdit && IsWindowEnabled(hInstallBtn)) {
                    wchar_t idBuf[256] = { 0 };
                    GetWindowTextW(hInstallEdit, idBuf, 256);
                    EnableWindow(hInstallBtn, FALSE);
                    std::thread(PerformCustomInstall, std::wstring(idBuf)).detach();
                    continue;
                }
            }
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    return 0;
}