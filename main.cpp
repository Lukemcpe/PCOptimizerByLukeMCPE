#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <string>
#include <vector>
#include <thread>
#include <fstream>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <locale>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(linker, "/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'")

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

HWND hTabCtrl, hLangCombo;
HWND grpApps, grpOpt;
HWND chkChrome, chkDiscord, chkIdea, chkSteam, chkPrism, chkLMStudio, chkMinecraft, chkEpic, chkWhatsApp, chkTelegram;
HWND chkPower, chkTemp, chkRestore, chkPreload, chkHiber, chkExplorer, chkMouse;
HWND hBtnExec, hLogBox;

HWND lblSearch, hSearchEdit, hSearchBtn, hSearchRes, lblInstall, hInstallEdit, hInstallBtn;

HFONT hFont = NULL;
HFONT hMonoFont = NULL;

std::vector<HMODULE> g_preloadedDLLs;

WINDOWPLACEMENT g_wpPrev = { sizeof(g_wpPrev) };
bool g_bFullscreen = false;
int g_currentLang = 0;

void SwitchTab(int tabIndex);
void PerformWingetSearch();
void PerformCustomInstall();

void ToggleFullscreen(HWND hwnd) {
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
    std::wofstream logFile("app_log.txt", std::ios::app);
    logFile.imbue(std::locale(""));
    if (logFile.is_open()) {
        logFile << msg << L"\n";
    }

    if (hLogBox) {
        int len = GetWindowTextLength(hLogBox);
        SendMessage(hLogBox, EM_SETSEL, (WPARAM)len, (LPARAM)len);
        SendMessage(hLogBox, EM_REPLACESEL, 0, (LPARAM)(msg + L"\r\n").c_str());
    }
}

std::wstring ConvertToWide(const std::string& str) {
    if (str.empty()) return L"";
    
    int len = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, str.c_str(), -1, NULL, 0);
    if (len > 0) {
        std::vector<wchar_t> wbuf(len);
        MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, wbuf.data(), len);
        return std::wstring(wbuf.data());
    }
    
    len = MultiByteToWideChar(CP_OEMCP, 0, str.c_str(), -1, NULL, 0);
    if (len > 0) {
        std::vector<wchar_t> wbuf(len);
        MultiByteToWideChar(CP_OEMCP, 0, str.c_str(), -1, wbuf.data(), len);
        return std::wstring(wbuf.data());
    }

    len = MultiByteToWideChar(CP_ACP, 0, str.c_str(), -1, NULL, 0);
    if (len > 0) {
        std::vector<wchar_t> wbuf(len);
        MultiByteToWideChar(CP_ACP, 0, str.c_str(), -1, wbuf.data(), len);
        return std::wstring(wbuf.data());
    }

    return L"";
}

int RunHiddenConsoleCommand(const std::string& cmd, bool logToUI = true, std::string* outOutput = nullptr) {
    std::string fullCmd = "cmd.exe /c " + cmd;
    std::vector<char> cmdBuf(fullCmd.begin(), fullCmd.end());
    cmdBuf.push_back('\0');

    SECURITY_ATTRIBUTES sa;
    sa.nLength = sizeof(SECURITY_ATTRIBUTES);
    sa.bInheritHandle = TRUE;
    sa.lpSecurityDescriptor = NULL;

    HANDLE hReadPipe, hWritePipe;
    if (!CreatePipe(&hReadPipe, &hWritePipe, &sa, 0)) {
        return -1;
    }

    SetHandleInformation(hReadPipe, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW | STARTF_USESTDHANDLES;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = hWritePipe;
    si.hStdError = hWritePipe;
    ZeroMemory(&pi, sizeof(pi));

    if (!CreateProcessA(NULL, cmdBuf.data(), NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        CloseHandle(hReadPipe);
        CloseHandle(hWritePipe);
        return -1;
    }

    CloseHandle(hWritePipe);

    std::string output;
    char buffer[128];
    DWORD bytesRead;
    while (ReadFile(hReadPipe, buffer, sizeof(buffer) - 1, &bytesRead, NULL) && bytesRead > 0) {
        buffer[bytesRead] = '\0';
        output += buffer;
    }

    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD exitCode = 0;
    GetExitCodeProcess(pi.hProcess, &exitCode);

    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    CloseHandle(hReadPipe);

    if (outOutput) {
        *outOutput = output;
    }

    if (logToUI && !output.empty()) {
        std::wstring wcontent = ConvertToWide(output);
        if (!wcontent.empty()) {
            LogMessage(wcontent);
        }
    }

    return (int)exitCode;
}

void EnsureWingetInstalled() {
    bool isEn = (g_currentLang == 1);
    LogMessage(isEn ? L"Checking Winget availability..." : L"Проверка наличия Winget в системе...");

    int checkRes = RunHiddenConsoleCommand("winget --version", false);
    if (checkRes == 0) {
        LogMessage(isEn ? L"Winget is installed and ready." : L"Winget обнаружен и готов к работе.");
        return;
    }

    LogMessage(isEn ? L"Winget is missing. Installing Winget..." : L"Winget не найден. Начинается автоматическая установка Winget...");

    std::string script =
        "powershell -Command \""
        "$ProgressPreference = 'SilentlyContinue'; "
        "Write-Host 'Downloading Microsoft.UI.Xaml...'; "
        "Invoke-WebRequest -Uri 'https://github.com/microsoft/microsoft-ui-xaml/releases/download/v2.8.6/Microsoft.UI.Xaml.2.8.x64.appx' -OutFile 'Xaml.appx'; "
        "Add-AppxPackage -Path 'Xaml.appx' -ErrorAction SilentlyContinue; "
        "Remove-Item 'Xaml.appx' -ErrorAction SilentlyContinue; "
        "Write-Host 'Downloading Winget bundle...'; "
        "Invoke-WebRequest -Uri 'https://aka.ms/getwinget' -OutFile 'Winget.msixbundle'; "
        "Add-AppxPackage -Path 'Winget.msixbundle'; "
        "Remove-Item 'Winget.msixbundle' -ErrorAction SilentlyContinue; "
        "\"";

    RunHiddenConsoleCommand(script, true);

    if (RunHiddenConsoleCommand("winget --version", false) == 0) {
        LogMessage(isEn ? L"Winget installed successfully." : L"Winget успешно установлен.");
    } else {
        LogMessage(isEn ? L"Failed to install Winget automatically." : L"Не удалось автоматически установить Winget. Проверьте подключение к интернету.");
    }
}

void UpdateLanguageUI(HWND hwnd) {
    bool isEn = (g_currentLang == 1);

    TCITEM tie;
    tie.mask = TCIF_TEXT;
    
    std::wstring tab0 = isEn ? L"Batch Install" : L"Пакетная установка";
    std::wstring tab1 = isEn ? L"Winget Search" : L"Поиск в Winget";
    
    tie.pszText = (LPWSTR)tab0.c_str();
    TabCtrl_SetItem(hTabCtrl, 0, &tie);
    tie.pszText = (LPWSTR)tab1.c_str();
    TabCtrl_SetItem(hTabCtrl, 1, &tie);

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

    LVCOLUMNW lvc = { 0 };
    lvc.mask = LVCF_TEXT;
    
    std::wstring col0 = isEn ? L"Name" : L"Имя";
    lvc.pszText = (LPWSTR)col0.c_str();
    ListView_SetColumn(hSearchRes, 0, &lvc);

    std::wstring col1 = isEn ? L"Package ID" : L"ID пакета";
    lvc.pszText = (LPWSTR)col1.c_str();
    ListView_SetColumn(hSearchRes, 1, &lvc);

    std::wstring col2 = isEn ? L"Version" : L"Версия";
    lvc.pszText = (LPWSTR)col2.c_str();
    ListView_SetColumn(hSearchRes, 2, &lvc);

    int curTab = TabCtrl_GetCurSel(hTabCtrl);
    SwitchTab(curTab);
    RedrawWindow(hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

void UpdateLayout(HWND hwnd, int width, int height) {
    if (!hTabCtrl || width == 0 || height == 0) return;

    SetWindowPos(hTabCtrl, NULL, 10, 10, width - 20, height - 20, SWP_NOZORDER);
    SetWindowPos(hLangCombo, HWND_TOP, width - 120, 12, 100, 150, SWP_SHOWWINDOW);

    int contentW = width - 40;
    int groupW = (contentW - 10) / 2;
    int groupH = 290;

    SetWindowPos(grpApps, NULL, 20, 40, groupW, groupH, SWP_NOZORDER);
    SetWindowPos(chkChrome, NULL, 30, 65, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkDiscord, NULL, 30, 90, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkIdea, NULL, 30, 115, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkSteam, NULL, 30, 140, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkPrism, NULL, 30, 165, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkLMStudio, NULL, 30, 190, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkMinecraft, NULL, 30, 215, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkEpic, NULL, 30, 240, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkWhatsApp, NULL, 30, 265, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkTelegram, NULL, 30, 290, groupW - 20, 20, SWP_NOZORDER);

    int optX = 20 + groupW + 10;
    SetWindowPos(grpOpt, NULL, optX, 40, groupW, groupH, SWP_NOZORDER);
    SetWindowPos(chkRestore, NULL, optX + 10, 60, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkPower, NULL, optX + 10, 85, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkTemp, NULL, optX + 10, 110, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkPreload, NULL, optX + 10, 135, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkHiber, NULL, optX + 10, 160, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkExplorer, NULL, optX + 10, 185, groupW - 20, 20, SWP_NOZORDER);
    SetWindowPos(chkMouse, NULL, optX + 10, 210, groupW - 20, 20, SWP_NOZORDER);

    SetWindowPos(hBtnExec, NULL, 20, 340, contentW, 40, SWP_NOZORDER);

    int logH = height - 390 - 25;
    if (logH < 60) logH = 60;
    SetWindowPos(hLogBox, NULL, 20, 390, contentW, logH, SWP_NOZORDER);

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
}

void SwitchTab(int tabIndex) {
    int showTab0 = (tabIndex == 0) ? SW_SHOW : SW_HIDE;
    int showTab1 = (tabIndex == 1) ? SW_SHOW : SW_HIDE;

    ShowWindow(grpApps, showTab0);
    ShowWindow(chkChrome, showTab0);
    ShowWindow(chkDiscord, showTab0);
    ShowWindow(chkIdea, showTab0);
    ShowWindow(chkSteam, showTab0);
    ShowWindow(chkPrism, showTab0);
    ShowWindow(chkLMStudio, showTab0);
    ShowWindow(chkMinecraft, showTab0);
    ShowWindow(chkEpic, showTab0);
    ShowWindow(chkWhatsApp, showTab0);
    ShowWindow(chkTelegram, showTab0);

    ShowWindow(grpOpt, showTab0);
    ShowWindow(chkRestore, showTab0);
    ShowWindow(chkPower, showTab0);
    ShowWindow(chkTemp, showTab0);
    ShowWindow(chkPreload, showTab0);
    ShowWindow(chkHiber, showTab0);
    ShowWindow(chkExplorer, showTab0);
    ShowWindow(chkMouse, showTab0);

    ShowWindow(hBtnExec, showTab0);
    ShowWindow(hLogBox, showTab0);

    ShowWindow(lblSearch, showTab1);
    ShowWindow(hSearchEdit, showTab1);
    ShowWindow(hSearchBtn, showTab1);
    ShowWindow(hSearchRes, showTab1);
    ShowWindow(lblInstall, showTab1);
    ShowWindow(hInstallEdit, showTab1);
    ShowWindow(hInstallBtn, showTab1);
}

void ExecuteTasks() {
    bool isEn = (g_currentLang == 1);
    LogMessage(isEn ? L"--- Tasks execution started ---" : L"--- Начало выполнения задач ---");

    if (SendMessage(chkRestore, BM_GETCHECK, 0, 0) == BST_CHECKED) {
        LogMessage(isEn ? L"Creating System Restore Point..." : L"Создание точки восстановления системы...");
        RunHiddenConsoleCommand("powershell -Command \"Enable-ComputerRestore -Drive 'C:\\' -ErrorAction SilentlyContinue\"", false);
        std::string cmd = "powershell -Command \"Checkpoint-Computer -Description 'C++ PC Optimizer' -RestorePointType 'MODIFY_SETTINGS'\"";
        int res = RunHiddenConsoleCommand(cmd, true);
        if (res == 0) LogMessage(isEn ? L"Restore Point created successfully." : L"Точка восстановления создана.");
        else LogMessage(isEn ? L"Error creating Restore Point." : L"Ошибка создания точки восстановления.");
    }

    auto installApp = [isEn](HWND chk, const std::string& wingetId, const std::wstring& name) {
        if (SendMessage(chk, BM_GETCHECK, 0, 0) == BST_CHECKED) {
            LogMessage((isEn ? L"Installing: " : L"Установка: ") + name + L"...");
            std::string cmd = "winget install --id " + wingetId + " -e --silent --disable-interactivity --accept-package-agreements --accept-source-agreements";
            int res = RunHiddenConsoleCommand(cmd, true);
            if (res == 0) LogMessage(name + (isEn ? L" installed successfully." : L" успешно установлена."));
            else LogMessage((isEn ? L"Error installing " : L"Ошибка установки ") + name);
        }
    };

    installApp(chkChrome, "Google.Chrome", L"Google Chrome");
    installApp(chkDiscord, "Discord.Discord", L"Discord");
    installApp(chkIdea, "JetBrains.IntelliJIDEA.Community", L"IntelliJ IDEA");
    installApp(chkSteam, "Valve.Steam", L"Steam");
    installApp(chkPrism, "PrismLauncher.PrismLauncher", L"Prism Launcher");
    installApp(chkLMStudio, "LMStudio.LMStudio", L"LM Studio");
    installApp(chkMinecraft, "Mojang.MinecraftLauncher", L"Minecraft Launcher");
    installApp(chkEpic, "EpicGames.EpicGamesLauncher", L"Epic Games Launcher");
    installApp(chkWhatsApp, "9NKSQGP7F2NH", L"WhatsApp");
    installApp(chkTelegram, "Telegram.TelegramDesktop", L"Telegram Desktop");

    if (SendMessage(chkPower, BM_GETCHECK, 0, 0) == BST_CHECKED) {
        LogMessage(isEn ? L"Activating Ultimate Performance mode..." : L"Активация режима Максимальной производительности...");
        std::string cmd = "powercfg /setactive 8c5e7fda-e8bf-4a96-9a85-a6e23a8c635c";
        int res = RunHiddenConsoleCommand(cmd, true);
        if (res == 0) LogMessage(isEn ? L"Power plan changed." : L"План электропитания изменен.");
        else LogMessage(isEn ? L"Error changing power plan." : L"Ошибка изменения плана электропитания.");
    }

    if (SendMessage(chkTemp, BM_GETCHECK, 0, 0) == BST_CHECKED) {
        LogMessage(isEn ? L"Cleaning Temp, Prefetch, and Recycle Bin..." : L"Очистка Temp, Prefetch и Корзины...");
        RunHiddenConsoleCommand("rd /s /q \"%temp%\" >nul 2>&1 & mkdir \"%temp%\" >nul 2>&1", false);
        RunHiddenConsoleCommand("rd /s /q C:\\Windows\\Temp >nul 2>&1 & mkdir C:\\Windows\\Temp >nul 2>&1", false);
        RunHiddenConsoleCommand("del /q /f /s C:\\Windows\\Prefetch\\* >nul 2>&1", false);
        RunHiddenConsoleCommand("powershell -Command \"Clear-RecycleBin -Force -ErrorAction SilentlyContinue\"", false);
        LogMessage(isEn ? L"Temp files, Prefetch, and Recycle Bin successfully cleaned." : L"Временные файлы, Prefetch и Корзина успешно очищены.");
    }

    if (SendMessage(chkPreload, BM_GETCHECK, 0, 0) == BST_CHECKED) {
        LogMessage(isEn ? L"Preloading system DLLs into cache..." : L"Предзагрузка системных DLL в кэш...");
        std::vector<std::wstring> dlls = {
            L"shell32.dll", L"ole32.dll", L"shlwapi.dll", 
            L"comctl32.dll", L"advapi32.dll", L"gdi32.dll", 
            L"user32.dll", L"setupapi.dll", L"dwmapi.dll"
        };
        int count = 0;
        for (const auto& dll : dlls) {
            HMODULE hMod = LoadLibraryW(dll.c_str());
            if (hMod) {
                g_preloadedDLLs.push_back(hMod);
                count++;
            }
        }
        LogMessage((isEn ? L"Successfully preloaded system DLLs: " : L"Успешно предзагружено системных DLL: ") + std::to_wstring(count));
    }

    if (SendMessage(chkHiber, BM_GETCHECK, 0, 0) == BST_CHECKED) {
        LogMessage(isEn ? L"Disabling Hibernation..." : L"Отключение гибернации...");
        int res = RunHiddenConsoleCommand("powercfg /h off", true);
        if (res == 0) LogMessage(isEn ? L"Hibernation disabled successfully." : L"Гибернация отключена.");
        else LogMessage(isEn ? L"Error disabling Hibernation." : L"Ошибка отключения гибернации.");
    }

    if (SendMessage(chkExplorer, BM_GETCHECK, 0, 0) == BST_CHECKED) {
        LogMessage(isEn ? L"Enabling hidden files and file extensions..." : L"Включение показа скрытых файлов и расширений...");
        HKEY hKey;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", 0, KEY_SET_VALUE, &hKey) == ERROR_SUCCESS) {
            DWORD hideExt = 0;
            DWORD hidden = 1;
            RegSetValueExW(hKey, L"HideFileExt", 0, REG_DWORD, (BYTE*)&hideExt, sizeof(hideExt));
            RegSetValueExW(hKey, L"Hidden", 0, REG_DWORD, (BYTE*)&hidden, sizeof(hidden));
            RegCloseKey(hKey);
            SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, NULL, NULL);
            LogMessage(isEn ? L"Explorer settings updated." : L"Настройки Проводника обновлены.");
        } else {
            LogMessage(isEn ? L"Error updating Explorer settings." : L"Ошибка обновления настроек Проводника.");
        }
    }

    if (SendMessage(chkMouse, BM_GETCHECK, 0, 0) == BST_CHECKED) {
        LogMessage(isEn ? L"Disabling pointer precision (1:1 input)..." : L"Отключение повышенной точности указателя (1:1)...");
        int mouseParams[3] = { 0, 0, 0 };
        SystemParametersInfoA(SPI_SETMOUSE, 0, mouseParams, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
        
        HKEY hKey;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Control Panel\\Mouse", 0, KEY_SET_VALUE, &hKey) == ERROR_SUCCESS) {
            const char* speed = "0";
            const char* thresh1 = "0";
            const char* thresh2 = "0";
            RegSetValueExA(hKey, "MouseSpeed", 0, REG_SZ, (BYTE*)speed, (DWORD)strlen(speed) + 1);
            RegSetValueExA(hKey, "MouseThreshold1", 0, REG_SZ, (BYTE*)thresh1, (DWORD)strlen(thresh1) + 1);
            RegSetValueExA(hKey, "MouseThreshold2", 0, REG_SZ, (BYTE*)thresh2, (DWORD)strlen(thresh2) + 1);
            RegCloseKey(hKey);
        }
        LogMessage(isEn ? L"Pointer precision disabled." : L"Повышенная точность указателя отключена.");
    }

    LogMessage(isEn ? L"--- All tasks completed ---" : L"--- Все задачи завершены ---");
    EnableWindow(hBtnExec, TRUE);
}

void PerformWingetSearch() {
    bool isEn = (g_currentLang == 1);
    wchar_t queryBuf[256];
    GetWindowTextW(hSearchEdit, queryBuf, 256);
    std::wstring wquery(queryBuf);
    if (wquery.empty()) {
        EnableWindow(hSearchBtn, TRUE);
        return;
    }

    ListView_DeleteAllItems(hSearchRes);

    int size = WideCharToMultiByte(CP_ACP, 0, wquery.c_str(), (int)wquery.length(), NULL, 0, NULL, NULL);
    std::string query(size, '\0');
    if (size > 0) {
        WideCharToMultiByte(CP_ACP, 0, wquery.c_str(), (int)wquery.length(), &query[0], size, NULL, NULL);
    }

    std::string cmd = "winget search \"" + query + "\" --disable-interactivity --accept-source-agreements";
    std::string content;
    RunHiddenConsoleCommand(cmd, false, &content);

    std::wstring resStr = ConvertToWide(content);
    if (!resStr.empty()) {
        std::wstringstream ss(resStr);
        std::wstring line;
        bool headerFound = false;

        while (std::getline(ss, line)) {
            if (!line.empty() && line.back() == L'\r') line.pop_back();
            if (line.empty()) continue;

            if (!headerFound) {
                if (line.find(L"---") != std::wstring::npos || 
                    line.find(L"─") != std::wstring::npos || 
                    line.find(L"—") != std::wstring::npos) 
                {
                    headerFound = true;
                    continue;
                }
                continue;
            }

            std::vector<std::wstring> parts;
            std::wstring current;
            int spaceCount = 0;
            for (size_t i = 0; i < line.size(); ++i) {
                wchar_t ch = line[i];
                if (ch == L' ') {
                    spaceCount++;
                } else {
                    if (spaceCount >= 2) {
                        if (!current.empty()) {
                            parts.push_back(current);
                            current.clear();
                        }
                    } else if (spaceCount == 1) {
                        current += L' ';
                    }
                    spaceCount = 0;
                    current += ch;
                }
            }
            if (!current.empty()) parts.push_back(current);

            if (parts.size() >= 2) {
                std::wstring name = parts[0];
                std::wstring id = parts[1];
                std::wstring ver = (parts.size() >= 3) ? parts[2] : L"";

                int itemIdx = ListView_GetItemCount(hSearchRes);
                LVITEMW lvi = { 0 };
                lvi.mask = LVIF_TEXT;
                lvi.iItem = itemIdx;
                lvi.iSubItem = 0;
                lvi.pszText = (LPWSTR)name.c_str();
                ListView_InsertItem(hSearchRes, &lvi);

                ListView_SetItemText(hSearchRes, itemIdx, 1, (LPWSTR)id.c_str());
                ListView_SetItemText(hSearchRes, itemIdx, 2, (LPWSTR)ver.c_str());
            }
        }
    }

    ListView_SetColumnWidth(hSearchRes, 0, LVSCW_AUTOSIZE_USEHEADER);
    ListView_SetColumnWidth(hSearchRes, 1, LVSCW_AUTOSIZE_USEHEADER);
    ListView_SetColumnWidth(hSearchRes, 2, LVSCW_AUTOSIZE_USEHEADER);

    EnableWindow(hSearchBtn, TRUE);
}

void PerformCustomInstall() {
    bool isEn = (g_currentLang == 1);

    wchar_t idBuf[256] = { 0 };
    GetWindowTextW(hInstallEdit, idBuf, 256);
    std::wstring wid(idBuf);

    if (wid.empty()) {
        MessageBoxW(NULL,
            isEn ? L"Please select a package from list or enter an ID." 
                 : L"Выберите пакет из списка или введите ID в поле ввода.",
            isEn ? L"Warning" : L"Внимание", MB_OK | MB_ICONWARNING);
        EnableWindow(hInstallBtn, TRUE);
        return;
    }

    std::string idStr(wid.begin(), wid.end());
    LogMessage((isEn ? L"Installation started for ID: " : L"Начата установка по ID: ") + wid);

    std::string cmd = "winget install --id " + idStr + " -e --silent --disable-interactivity --accept-package-agreements --accept-source-agreements";
    int res = RunHiddenConsoleCommand(cmd, true);

    if (res == 0) {
        MessageBoxW(NULL, (isEn ? L"Package " + wid + L" installed successfully!" : L"Пакет " + wid + L" успешно установлен!").c_str(), isEn ? L"Success" : L"Успех", MB_OK | MB_ICONINFORMATION);
        LogMessage((isEn ? L"Package " : L"Пакет ") + wid + (isEn ? L" installed successfully." : L" успешно установлен."));
    } else {
        MessageBoxW(NULL, (isEn ? L"Error installing package " + wid : L"Ошибка установки пакета " + wid).c_str(), isEn ? L"Error" : L"Ошибка", MB_OK | MB_ICONERROR);
        LogMessage((isEn ? L"Error installing " : L"Ошибка установки ") + wid);
    }

    EnableWindow(hInstallBtn, TRUE);
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
    case WM_CREATE: {
        hFont = CreateFont(16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
        hMonoFont = CreateFont(14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");

        hTabCtrl = CreateWindow(WC_TABCONTROL, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 10, 10, 580, 550, hwnd, (HMENU)ID_TABCTRL, NULL, NULL);
        SendMessage(hTabCtrl, WM_SETFONT, (WPARAM)hFont, TRUE);

        TCITEM tie;
        tie.mask = TCIF_TEXT;
        tie.pszText = (LPWSTR)L"Пакетная установка";
        TabCtrl_InsertItem(hTabCtrl, 0, &tie);
        tie.pszText = (LPWSTR)L"Поиск в Winget";
        TabCtrl_InsertItem(hTabCtrl, 1, &tie);

        hLangCombo = CreateWindow(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL, 480, 12, 100, 150, hwnd, (HMENU)ID_COMBO_LANG, NULL, NULL);
        SendMessage(hLangCombo, CB_ADDSTRING, 0, (LPARAM)L"Русский");
        SendMessage(hLangCombo, CB_ADDSTRING, 0, (LPARAM)L"English");
        SendMessage(hLangCombo, CB_SETCURSEL, 0, 0);

        grpApps = CreateWindow(L"BUTTON", L"Установка программ (Winget)", WS_CHILD | BS_GROUPBOX, 20, 40, 270, 290, hwnd, NULL, NULL, NULL);
        chkChrome = CreateWindow(L"BUTTON", L"Google Chrome", WS_CHILD | BS_AUTOCHECKBOX, 30, 65, 240, 20, hwnd, (HMENU)ID_CHK_CHROME, NULL, NULL);
        chkDiscord = CreateWindow(L"BUTTON", L"Discord", WS_CHILD | BS_AUTOCHECKBOX, 30, 90, 240, 20, hwnd, (HMENU)ID_CHK_DISCORD, NULL, NULL);
        chkIdea = CreateWindow(L"BUTTON", L"IntelliJ IDEA", WS_CHILD | BS_AUTOCHECKBOX, 30, 115, 240, 20, hwnd, (HMENU)ID_CHK_IDEA, NULL, NULL);
        chkSteam = CreateWindow(L"BUTTON", L"Steam", WS_CHILD | BS_AUTOCHECKBOX, 30, 140, 240, 20, hwnd, (HMENU)ID_CHK_STEAM, NULL, NULL);
        chkPrism = CreateWindow(L"BUTTON", L"Prism Launcher", WS_CHILD | BS_AUTOCHECKBOX, 30, 165, 240, 20, hwnd, (HMENU)ID_CHK_PRISM, NULL, NULL);
        chkLMStudio = CreateWindow(L"BUTTON", L"LM Studio", WS_CHILD | BS_AUTOCHECKBOX, 30, 190, 240, 20, hwnd, (HMENU)ID_CHK_LMSTUDIO, NULL, NULL);
        chkMinecraft = CreateWindow(L"BUTTON", L"Minecraft Launcher", WS_CHILD | BS_AUTOCHECKBOX, 30, 215, 240, 20, hwnd, (HMENU)ID_CHK_MINECRAFT, NULL, NULL);
        chkEpic = CreateWindow(L"BUTTON", L"Epic Games Launcher", WS_CHILD | BS_AUTOCHECKBOX, 30, 240, 240, 20, hwnd, (HMENU)ID_CHK_EPIC, NULL, NULL);
        chkWhatsApp = CreateWindow(L"BUTTON", L"WhatsApp", WS_CHILD | BS_AUTOCHECKBOX, 30, 265, 240, 20, hwnd, (HMENU)ID_CHK_WHATSAPP, NULL, NULL);
        chkTelegram = CreateWindow(L"BUTTON", L"Telegram Desktop", WS_CHILD | BS_AUTOCHECKBOX, 30, 290, 240, 20, hwnd, (HMENU)ID_CHK_TELEGRAM, NULL, NULL);

        grpOpt = CreateWindow(L"BUTTON", L"Оптимизация Windows", WS_CHILD | BS_GROUPBOX, 300, 40, 280, 290, hwnd, NULL, NULL, NULL);
        chkRestore = CreateWindow(L"BUTTON", L"Создать точку восстановления", WS_CHILD | BS_AUTOCHECKBOX, 310, 60, 260, 20, hwnd, (HMENU)ID_CHK_RESTORE, NULL, NULL);
        SendMessage(chkRestore, BM_SETCHECK, BST_CHECKED, 0);

        chkPower = CreateWindow(L"BUTTON", L"Включить 'Макс. производительность'", WS_CHILD | BS_AUTOCHECKBOX, 310, 85, 260, 20, hwnd, (HMENU)ID_CHK_POWER, NULL, NULL);
        chkTemp = CreateWindow(L"BUTTON", L"Очистить Temp, Prefetch и Корзину", WS_CHILD | BS_AUTOCHECKBOX, 310, 110, 260, 20, hwnd, (HMENU)ID_CHK_TEMP, NULL, NULL);
        chkPreload = CreateWindow(L"BUTTON", L"Предзагрузка системных DLL", WS_CHILD | BS_AUTOCHECKBOX, 310, 135, 260, 20, hwnd, (HMENU)ID_CHK_PRELOAD, NULL, NULL);
        chkHiber = CreateWindow(L"BUTTON", L"Отключение гибернации (powercfg /h off)", WS_CHILD | BS_AUTOCHECKBOX, 310, 160, 260, 20, hwnd, (HMENU)ID_CHK_HIBER, NULL, NULL);
        chkExplorer = CreateWindow(L"BUTTON", L"Отображение скрытых файлов и расширений", WS_CHILD | BS_AUTOCHECKBOX, 310, 185, 260, 20, hwnd, (HMENU)ID_CHK_EXPLORER, NULL, NULL);
        chkMouse = CreateWindow(L"BUTTON", L"Отключить повышенную точность (1:1)", WS_CHILD | BS_AUTOCHECKBOX, 310, 210, 260, 20, hwnd, (HMENU)ID_CHK_MOUSE, NULL, NULL);

        hBtnExec = CreateWindow(L"BUTTON", L"Выполнить выбранное", WS_TABSTOP | WS_CHILD | BS_DEFPUSHBUTTON, 20, 340, 560, 40, hwnd, (HMENU)ID_BTN_EXEC, (HINSTANCE)GetWindowLongPtr(hwnd, GWLP_HINSTANCE), NULL);
        hLogBox = CreateWindowEx(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY, 20, 390, 560, 150, hwnd, (HMENU)ID_LOG_BOX, NULL, NULL);

        lblSearch = CreateWindow(L"STATIC", L"Поиск программ в репозитории Winget:", WS_CHILD, 20, 45, 560, 20, hwnd, NULL, NULL, NULL);
        hSearchEdit = CreateWindowEx(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL, 20, 70, 430, 25, hwnd, (HMENU)ID_SEARCH_EDIT, NULL, NULL);
        hSearchBtn = CreateWindow(L"BUTTON", L"Искать", WS_CHILD | BS_PUSHBUTTON, 460, 70, 120, 25, hwnd, (HMENU)ID_SEARCH_BTN, NULL, NULL);

        hSearchRes = CreateWindowEx(WS_EX_CLIENTEDGE, WC_LISTVIEW, L"", 
            WS_CHILD | LVS_REPORT | LVS_SINGLESEL | WS_VSCROLL | WS_HSCROLL, 
            20, 105, 560, 370, hwnd, (HMENU)ID_SEARCH_RES, NULL, NULL);
        
        ListView_SetExtendedListViewStyle(hSearchRes, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);

        LVCOLUMNW lvc = { 0 };
        lvc.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;

        lvc.iSubItem = 0; lvc.cx = 240; lvc.pszText = (LPWSTR)L"Имя";
        ListView_InsertColumn(hSearchRes, 0, &lvc);
        lvc.iSubItem = 1; lvc.cx = 200; lvc.pszText = (LPWSTR)L"ID пакета";
        ListView_InsertColumn(hSearchRes, 1, &lvc);
        lvc.iSubItem = 2; lvc.cx = 100; lvc.pszText = (LPWSTR)L"Версия";
        ListView_InsertColumn(hSearchRes, 2, &lvc);

        lblInstall = CreateWindow(L"STATIC", L"ID пакета:", WS_CHILD, 20, 490, 90, 25, hwnd, NULL, NULL, NULL);
        hInstallEdit = CreateWindowEx(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL, 110, 488, 300, 25, hwnd, (HMENU)ID_INSTALL_EDIT, NULL, NULL);
        hInstallBtn = CreateWindow(L"BUTTON", L"Установить выбранное", WS_CHILD | BS_PUSHBUTTON, 420, 488, 160, 25, hwnd, (HMENU)ID_INSTALL_BTN, NULL, NULL);

        EnumChildWindows(hwnd, [](HWND child, LPARAM font) -> BOOL {
            SendMessage(child, WM_SETFONT, font, TRUE);
            return TRUE;
        }, (LPARAM)hFont);

        SendMessage(hLogBox, WM_SETFONT, (WPARAM)hMonoFont, TRUE);

        SwitchTab(0);
        LogMessage(L"Система готова. Нажмите F11 или Alt+Enter для полноэкранного режима.");

        std::thread(EnsureWingetInstalled).detach();
    }
    break;

    case WM_SIZE: {
        int width = LOWORD(lParam);
        int height = HIWORD(lParam);
        UpdateLayout(hwnd, width, height);
    }
    break;

    case WM_SYSKEYDOWN:
        if (wParam == VK_RETURN && (lParam & (1 << 29))) {
            ToggleFullscreen(hwnd);
        }
        break;

    case WM_NOTIFY: {
        LPNMHDR pnmh = (LPNMHDR)lParam;
        if (pnmh->idFrom == ID_TABCTRL && pnmh->code == TCN_SELCHANGE) {
            int sel = TabCtrl_GetCurSel(hTabCtrl);
            SwitchTab(sel);
        }
        else if (pnmh->idFrom == ID_SEARCH_RES) {
            if (pnmh->code == NM_CLICK || pnmh->code == LVN_ITEMCHANGED) {
                LPNMLISTVIEW pItem = (LPNMLISTVIEW)lParam;
                int itemIdx = -1;
                if (pnmh->code == LVN_ITEMCHANGED && (pItem->uChanged & LVIF_STATE)) {
                    itemIdx = pItem->iItem;
                } else if (pnmh->code == NM_CLICK) {
                    itemIdx = pItem->iItem;
                }
                if (itemIdx != -1) {
                    wchar_t idBuf[256] = { 0 };
                    ListView_GetItemText(hSearchRes, itemIdx, 1, idBuf, 256);
                    if (wcslen(idBuf) > 0) {
                        SetWindowTextW(hInstallEdit, idBuf);
                    }
                }
            }
            else if (pnmh->code == NM_DBLCLK) {
                LPNMITEMACTIVATE pItemAct = (LPNMITEMACTIVATE)lParam;
                if (pItemAct->iItem != -1) {
                    wchar_t idBuf[256] = { 0 };
                    ListView_GetItemText(hSearchRes, pItemAct->iItem, 1, idBuf, 256);
                    if (wcslen(idBuf) > 0) {
                        SetWindowTextW(hInstallEdit, idBuf);
                        EnableWindow(hInstallBtn, FALSE);
                        std::thread(PerformCustomInstall).detach();
                    }
                }
            }
        }
    }
    break;

    case WM_COMMAND:
        if (LOWORD(wParam) == ID_COMBO_LANG && HIWORD(wParam) == CBN_SELCHANGE) {
            int sel = SendMessage(hLangCombo, CB_GETCURSEL, 0, 0);
            if (sel != CB_ERR && sel != g_currentLang) {
                g_currentLang = sel;
                UpdateLanguageUI(hwnd);
            }
        }
        else if (LOWORD(wParam) == ID_BTN_EXEC) {
            EnableWindow(hBtnExec, FALSE);
            std::thread(ExecuteTasks).detach();
        }
        else if (LOWORD(wParam) == ID_SEARCH_BTN) {
            EnableWindow(hSearchBtn, FALSE);
            std::thread(PerformWingetSearch).detach();
        }
        else if (LOWORD(wParam) == ID_INSTALL_BTN) {
            EnableWindow(hInstallBtn, FALSE);
            std::thread(PerformCustomInstall).detach();
        }
        break;

    case WM_DESTROY:
        if (hFont) DeleteObject(hFont);
        if (hMonoFont) DeleteObject(hMonoFont);
        for (HMODULE hMod : g_preloadedDLLs) {
            if (hMod) FreeLibrary(hMod);
        }
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR pCmdLine, int nCmdShow) {
    if (!IsUserAnAdmin()) {
        wchar_t szPath[MAX_PATH];
        GetModuleFileNameW(NULL, szPath, MAX_PATH);

        SHELLEXECUTEINFOW sei = { sizeof(sei) };
        sei.lpVerb = L"runas";
        sei.lpFile = szPath;
        sei.nShow = SW_NORMAL;

        if (ShellExecuteExW(&sei)) {
            return 0;
        } else {
            MessageBoxW(NULL, L"Для работы программы требуются права администратора!", L"Ошибка прав", MB_OK | MB_ICONERROR);
            return 0;
        }
    }

    INITCOMMONCONTROLSEX icex;
    icex.dwSize = sizeof(INITCOMMONCONTROLSEX);
    icex.dwICC = ICC_TAB_CLASSES | ICC_LISTVIEW_CLASSES;
    InitCommonControlsEx(&icex);

    const wchar_t CLASS_NAME[] = L"OptimizerClass";
    WNDCLASS wc = {};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW);
    wc.hIcon = LoadIcon(hInstance, MAKEINTRESOURCE(1));

    if (!RegisterClass(&wc)) return 0;

    HWND hwnd = CreateWindowEx(
        0, CLASS_NAME, L"PC Setup & Optimizer (C++)",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 615, 605,
        NULL, NULL, hInstance, NULL
    );

    if (!hwnd) return 0;

    ShowWindow(hwnd, nCmdShow);

    MSG msg = {};
    while (GetMessage(&msg, NULL, 0, 0)) {
        if (msg.message == WM_KEYDOWN) {
            if (msg.wParam == VK_F11) {
                ToggleFullscreen(hwnd);
                continue;
            }
            if (msg.wParam == VK_RETURN) {
                HWND hFocus = GetFocus();
                if (hFocus == hSearchEdit && IsWindowEnabled(hSearchBtn)) {
                    EnableWindow(hSearchBtn, FALSE);
                    std::thread(PerformWingetSearch).detach();
                    continue;
                } else if (hFocus == hInstallEdit && IsWindowEnabled(hInstallBtn)) {
                    EnableWindow(hInstallBtn, FALSE);
                    std::thread(PerformCustomInstall).detach();
                    continue;
                }
            }
        }
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    return 0;
}
