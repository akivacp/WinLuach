// =============================================================================
// WinLuach - Hebrew Calendar Application
// File:    WinLuachApp.cpp
// Purpose: MFC application class implementation.
//          Initialises the app, loads settings, creates the main frame.
// =============================================================================
//
// CHANGELOG:
// v0.1.0 - Initial implementation. MFC app init, settings load,
//          main frame creation.
// =============================================================================

#include "pch.h"
#include "WinLuachApp.h"
#include "MainFrame.h"
#include <shobjidl.h>
#include <propkey.h>
#include <propvarutil.h>
#include <ShlObj.h>
#include <shellapi.h>
#pragma comment(lib, "Ole32.lib")
#pragma comment(lib, "Propsys.lib")

// The one global application object
CWinLuachApp theApp;

static std::wstring ExecutableDirectory()
{
    std::wstring path = GetWinLuachExecutablePath();
    size_t slash = path.find_last_of(L"\\/");
    return slash == std::wstring::npos ? L"" : path.substr(0, slash + 1);
}

static bool IsRegularFile(const std::wstring& path)
{
    DWORD attrs = GetFileAttributesW(path.c_str());
    return attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_DIRECTORY);
}

static bool LaunchProgram(const std::wstring& exe, const std::wstring& arguments, bool inheritHandles = false)
{
    if (exe.empty()) return false;
    std::wstring command = L"\"" + exe + L"\" " + arguments;
    STARTUPINFOW startup = { sizeof(startup) };
    PROCESS_INFORMATION process = {};
    BOOL ok = CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, inheritHandles,
        0, nullptr, nullptr, &startup, &process);
    if (ok) { CloseHandle(process.hThread); CloseHandle(process.hProcess); }
    return ok != FALSE;
}

static bool CreateInstallShortcut(const std::wstring& executable)
{
    wchar_t programs[MAX_PATH] = {};
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_PROGRAMS, nullptr, 0, programs))) return false;
    std::wstring shortcut = std::wstring(programs) + L"\\WinLuach.lnk";
    if (IsRegularFile(shortcut)) return true;
    HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    IShellLinkW* link = nullptr;
    IPersistFile* file = nullptr;
    HRESULT result = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
        IID_IShellLinkW, reinterpret_cast<void**>(&link));
    if (SUCCEEDED(result)) result = link->SetPath(executable.c_str());
    if (SUCCEEDED(result)) result = link->SetWorkingDirectory(executable.substr(0, executable.find_last_of(L"\\/")).c_str());
    if (SUCCEEDED(result)) result = link->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&file));
    if (SUCCEEDED(result)) result = file->Save(shortcut.c_str(), TRUE);
    if (file) file->Release();
    if (link) link->Release();
    if (SUCCEEDED(initialized)) CoUninitialize();
    return SUCCEEDED(result);
}

bool CWinLuachApp::StartRestartHelper(const std::wstring& executable, int windowState)
{
    // The inherited handle remains valid even if this process exits immediately.
    HANDLE parent = nullptr;
    if (!DuplicateHandle(GetCurrentProcess(), GetCurrentProcess(), GetCurrentProcess(),
        &parent, SYNCHRONIZE, TRUE, 0)) return false;
    std::wstring args = L"--restart-wait " + std::to_wstring(reinterpret_cast<UINT_PTR>(parent));
    if (windowState >= 0) args += L" " + std::to_wstring(windowState);
    bool started = LaunchProgram(executable, args, true);
    CloseHandle(parent);
    return started;
}

bool CWinLuachApp::InstallPortableCopy(CWnd* owner)
{
    if (!IsWinLuachPortableMode()) return false;
    wchar_t local[MAX_PATH] = {};
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, local)))
    {
        owner->MessageBox(L"Could not locate the per-user installation folder.", L"WinLuach", MB_ICONERROR);
        return false;
    }
    std::wstring directory = std::wstring(local) + L"\\Programs\\WinLuach";
    std::wstring destination = directory + L"\\WinLuach.exe";
    if (CompareStringOrdinal(destination.c_str(), -1, GetWinLuachExecutablePath().c_str(),
        -1, TRUE) == CSTR_EQUAL || IsRegularFile(directory + L"\\WinLuach.portable"))
    {
        owner->MessageBox(L"Choose a separate non-portable installation folder.", L"WinLuach", MB_ICONERROR);
        return false;
    }
    if (IsRegularFile(destination))
    {
        owner->MessageBox(L"An installation already exists in the per-user Programs folder. Use that installation or move it before installing this copy.", L"WinLuach", MB_ICONWARNING);
        return false;
    }
    if (owner->MessageBox((L"Install WinLuach to " + destination +
        L", add a Start menu shortcut, and restart there? Existing Documents/WinLuach data will be kept; missing data will be copied from this portable folder.").c_str(),
        L"Install WinLuach", MB_YESNO | MB_ICONQUESTION) != IDYES) return false;
    if (SHCreateDirectoryExW(nullptr, directory.c_str(), nullptr) != ERROR_SUCCESS &&
        GetFileAttributesW(directory.c_str()) == INVALID_FILE_ATTRIBUTES)
    {
        owner->MessageBox(L"Could not create the installation folder.", L"WinLuach", MB_ICONERROR);
        return false;
    }
    if (!SaveSettings(m_settings) || !CopyFileW(GetWinLuachExecutablePath().c_str(), destination.c_str(), TRUE))
    {
        owner->MessageBox(L"Could not save settings or copy the executable.", L"WinLuach", MB_ICONERROR);
        return false;
    }
    // Resolve normal storage without migrating legacy files over portable data.
    SetWinLuachPortableMode(false);
    std::wstring normalDir = GetWinLuachDataDirectory();
    SetWinLuachPortableMode(true);
    for (const wchar_t* name : { L"settings.json", L"events.json", L"locations.json" })
    {
        std::wstring source = ExecutableDirectory() + name;
        std::wstring target = normalDir + L"\\" + name;
        if (IsRegularFile(source) && !IsRegularFile(target) && !CopyFileW(source.c_str(), target.c_str(), TRUE))
        {
            DeleteFileW(destination.c_str());
            owner->MessageBox(L"Could not copy portable data. The portable files remain unchanged.", L"WinLuach", MB_ICONERROR);
            return false;
        }
    }
    if (!StartRestartHelper(destination))
    {
        owner->MessageBox(L"The installed copy could not be started. Open it from the per-user Programs folder.", L"WinLuach", MB_ICONERROR);
        return false;
    }
    if (!CreateInstallShortcut(destination))
        owner->MessageBox(L"WinLuach was installed, but the Start menu shortcut could not be created.", L"WinLuach", MB_ICONWARNING);
    return true;
}

static void RegisterJumpList()
{
    HRESULT hrInit = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    bool shouldUninit = SUCCEEDED(hrInit);

    ICustomDestinationList* pDL = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_DestinationList, nullptr, CLSCTX_INPROC_SERVER,
        IID_ICustomDestinationList, (void**)&pDL);
    if (FAILED(hr) || !pDL)
    {
        if (shouldUninit) CoUninitialize();
        return;
    }

    pDL->SetAppID(L"WinLuach.WinLuach");

    UINT minSlots = 0;
    IObjectArray* pRemoved = nullptr;
    hr = pDL->BeginList(&minSlots, IID_IObjectArray, (void**)&pRemoved);
    if (pRemoved) pRemoved->Release();

    if (SUCCEEDED(hr))
    {
        IObjectCollection* pColl = nullptr;
        hr = CoCreateInstance(CLSID_EnumerableObjectCollection, nullptr, CLSCTX_INPROC_SERVER,
            IID_IObjectCollection, (void**)&pColl);
        if (SUCCEEDED(hr) && pColl)
        {
            wchar_t exePath[MAX_PATH] = {};
            GetModuleFileNameW(nullptr, exePath, MAX_PATH);

            struct { const wchar_t* title; const wchar_t* args; const wchar_t* desc; } tasks[] =
            {
                { L"Show WinLuach",   L"/show",      L"Open the WinLuach calendar"   },
                { L"Countdown Clock", L"/countdown", L"Open the countdown clock"      },
                { L"Options",         L"/options",   L"Open WinLuach options"         },
            };

            for (auto& t : tasks)
            {
                IShellLinkW* pLink = nullptr;
                if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                    IID_IShellLinkW, (void**)&pLink)) || !pLink) continue;

                pLink->SetPath(exePath);
                pLink->SetArguments(t.args);
                pLink->SetDescription(t.desc);
                pLink->SetIconLocation(exePath, 0);

                IPropertyStore* pPS = nullptr;
                if (SUCCEEDED(pLink->QueryInterface(IID_IPropertyStore, (void**)&pPS)) && pPS)
                {
                    PROPVARIANT pv;
                    InitPropVariantFromString(L"WinLuach.WinLuach", &pv);
                    pPS->SetValue(PKEY_AppUserModel_ID, pv);
                    PropVariantClear(&pv);

                    InitPropVariantFromString(t.title, &pv);
                    pPS->SetValue(PKEY_Title, pv);
                    PropVariantClear(&pv);

                    pPS->Commit();
                    pPS->Release();
                }

                pColl->AddObject(pLink);
                pLink->Release();
            }

            IObjectArray* pArray = nullptr;
            if (SUCCEEDED(pColl->QueryInterface(IID_IObjectArray, (void**)&pArray)) && pArray)
            {
                pDL->AddUserTasks(pArray);
                pArray->Release();
            }
            pColl->Release();
        }
        pDL->CommitList();
    }

    pDL->Release();
    if (shouldUninit) CoUninitialize();
}

BEGIN_MESSAGE_MAP(CWinLuachApp, CWinApp)
END_MESSAGE_MAP()

// Constructor — nothing to do, MFC handles initialisation
CWinLuachApp::CWinLuachApp()
{
}

// InitInstance — called once at startup.
// Loads settings, creates the main window, and shows it.
BOOL CWinLuachApp::InitInstance()
{
    // Standard MFC initialisation
    CWinApp::InitInstance();

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv && (argc == 3 || argc == 4) && wcscmp(argv[1], L"--restart-wait") == 0)
    {
        HANDLE parent = reinterpret_cast<HANDLE>(static_cast<UINT_PTR>(wcstoull(argv[2], nullptr, 10)));
        std::wstring restore = argc == 4 ? L"--restore-windows " + std::to_wstring(_wtoi(argv[3])) : L"";
        LocalFree(argv);
        if (parent)
        {
            DWORD result = WaitForSingleObject(parent, INFINITE);
            CloseHandle(parent);
            if (result == WAIT_OBJECT_0) LaunchProgram(GetWinLuachExecutablePath(), restore);
        }
        return FALSE;
    }
    bool requestPortable = false;
    int restoreWindows = -1;
    if (argv)
    {
        for (int i = 1; i < argc; ++i)
        {
            if (wcscmp(argv[i], L"--portable") == 0) requestPortable = true;
            else if (wcscmp(argv[i], L"--restore-windows") == 0 && i + 1 < argc)
                restoreWindows = _wtoi(argv[++i]);
        }
        LocalFree(argv);
    }
    std::wstring marker = ExecutableDirectory() + L"WinLuach.portable";
    if (requestPortable)
    {
        HANDLE file = CreateFileW(marker.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
            OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
        {
            AfxMessageBox(L"Portable mode requires a writable program folder.", MB_ICONERROR);
            return FALSE;
        }
        CloseHandle(file);
    }
    SetWinLuachPortableMode(requestPortable || IsRegularFile(marker));

    // Must be called before any window or Jump List registration.
    SetCurrentProcessExplicitAppUserModelID(L"WinLuach.WinLuach");

    // Parse command-line arguments: 0=show, 1=countdown, 2=options
    int action = 0;
    LPCWSTR cmd = GetCommandLineW();
    if (cmd)
    {
        if (wcsstr(cmd, L"/scheduler")) action = 3;
        else if (wcsstr(cmd, L"/countdown")) action = 1;
        else if (wcsstr(cmd, L"/options")) action = 2;
    }

    m_singleInstanceMutex = CreateMutexW(nullptr, TRUE, L"Local\\WinLuachSingleInstance");
    if (m_singleInstanceMutex && GetLastError() == ERROR_ALREADY_EXISTS)
    {
        if (HWND hwnd = FindWindowW(nullptr, L"WinLuach - Hebrew Calendar"))
        {
            PostMessageW(hwnd, WM_WINLUACH_COMMAND, (WPARAM)action, 0);
            if (action == 0 || action == 2) SetForegroundWindow(hwnd);
        }
        CloseHandle(m_singleInstanceMutex);
        m_singleInstanceMutex = nullptr;
        return FALSE;
    }

    // Enable visual styles (Windows XP+ themed controls)
    InitCommonControls();

    // Load saved settings (fills with defaults on first run)
    LoadSettings(m_settings);
    m_saveOnExit = true;
    if (action == 3 && !m_settings.scheduledLaunchWhenClosed) return FALSE;

    // Create and show the main frame
    CMainFrame* pFrame = new CMainFrame();
    if (!pFrame->Create())
        return FALSE;

    m_pMainWnd = pFrame;

    // Register Jump List tasks (taskbar right-click menu).
    RegisterJumpList();

    // Minimized startup works independently of tray settings. OnSize routes
    // minimization to the tray only when that behavior is configured.
    if (restoreWindows >= 0 && (restoreWindows & 8))
        pFrame->ShowWindow(SW_HIDE);
    else if (restoreWindows >= 0 && (restoreWindows & 16))
        pFrame->ShowWindow(SW_SHOWMINIMIZED);
    else if (action == 3)
        pFrame->ShowWindow(SW_HIDE);
    else if (m_settings.minimizeOnStartup && action != 2)
        pFrame->ShowWindow(SW_SHOWMINNOACTIVE);
    else {
        pFrame->ShowWindow(SW_SHOW);
        pFrame->UpdateWindow();
    }

    pFrame->CheckObservanceAutomation();

    // Route to the requested view (countdown clock or options) if specified.
    if (action != 0)
        pFrame->SendMessageW(WM_WINLUACH_COMMAND, action, 0);

    // Open the countdown clock automatically when configured.
    if (restoreWindows >= 0)
        pFrame->RestoreRestartWindows(restoreWindows);
    else if (action == 0 && m_settings.countdownOpenOnStartup)
        pFrame->SendMessageW(WM_COMMAND, ID_VIEW_COUNTDOWN, 0);

    return TRUE;
}

// ExitInstance — called once at shutdown.
// Saves settings before the app closes.
int CWinLuachApp::ExitInstance()
{
    if (m_saveOnExit) SaveSettings(m_settings);
    if (m_singleInstanceMutex)
    {
        ReleaseMutex(m_singleInstanceMutex);
        CloseHandle(m_singleInstanceMutex);
        m_singleInstanceMutex = nullptr;
    }
    return CWinApp::ExitInstance();
}
