/*
 * Battle for Bikini Bottom launcher.
 *
 * launcher.exe lets the user pick an ISO or CISO, build the game, and play it.
 * The same binary is copied to Spongebob/Spongebob.exe. In that file name it
 * unpacks Game.iso or Game.ciso on first run and starts moderngekko-run.exe.
 */

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <strsafe.h>
#include <winreg.h>
#include <wchar.h>
#include <stdlib.h>
#include <string.h>

#define MAXP 4096
#define APP_TITLE L"Battle for Bikini Bottom Launcher"

#define IDC_SELECT_ISO 1001
#define IDC_BUILD 1002
#define IDC_PLAY 1003
#define IDC_ISO_PATH 1004
#define IDC_STATUS 1005
#define IDC_CONTROLS 1006
#define IDC_CORE_STATIC 1007
#define IDC_CORE_JIT 1008
#define IDC_INSTALL 1009
#define IDC_IMAGE_ISO 1010
#define IDC_IMAGE_CISO 1011
#define IDC_PACKAGE_PLAY 1101
#define IDC_PACKAGE_CONTROLS 1102
#define IDC_PACKAGE_CORE_STATIC 1103
#define IDC_PACKAGE_CORE_JIT 1104
#define TIMER_BUILD 1
#define TIMER_INSTALL 2

static HINSTANCE g_instance;
static HWND g_hwnd;
static HWND g_isoLabel;
static HWND g_status;
static HWND g_btnSelect;
static HWND g_btnBuild;
static HWND g_btnPlay;
static HWND g_btnInstall;
static HFONT g_fontTitle;
static HFONT g_fontSubtitle;
static HFONT g_fontNormal;
static HFONT g_fontBold;
static HFONT g_fontSmall;
static HBRUSH g_bgBrush;
static COLORREF g_bgColor;
static int g_dpi = 96;
static WCHAR g_root[MAXP];
static WCHAR g_iso[MAXP];
static WCHAR g_image_iso[MAXP];
static WCHAR g_image_ciso[MAXP];
static BOOL g_use_ciso_image;
static WCHAR g_logPath[MAXP];
static HANDLE g_buildProcess;
static HANDLE g_installProcess;
static BOOL g_building;
static BOOL g_installing;
static WCHAR g_installLogPath[MAXP];
static BOOL g_use_jit;
static BOOL g_core_from_cmdline;
static WCHAR g_lastStatus[512];

static int S(int value)
{
    return MulDiv(value, g_dpi, 96);
}

static BOOL FileExists(const WCHAR *path)
{
    DWORD attrs = GetFileAttributesW(path);
    return attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_DIRECTORY);
}

static void CopyString(WCHAR *dest, size_t count, const WCHAR *src)
{
    if (count == 0)
        return;
    wcsncpy(dest, src, count - 1);
    dest[count - 1] = L'\0';
}

static void JoinPath(WCHAR *dest, size_t count, const WCHAR *dir, const WCHAR *name)
{
    StringCchPrintfW(dest, count, L"%s\\%s", dir, name);
}

static BOOL GetExecutableDirectory(WCHAR *dir, size_t count)
{
    if (GetModuleFileNameW(NULL, dir, (DWORD)count) == 0)
        return FALSE;
    WCHAR *slash = wcsrchr(dir, L'\\');
    if (!slash)
        slash = wcsrchr(dir, L'/');
    if (!slash)
        return FALSE;
    *slash = L'\0';
    return TRUE;
}

static BOOL ReadCoreSetting(const WCHAR *dir)
{
    WCHAR iniPath[MAXP];
    WCHAR value[32];

    JoinPath(iniPath, MAXP, dir, L"launcher.ini");
    GetPrivateProfileStringW(L"launcher", L"core", L"static", value, 32, iniPath);
    return _wcsicmp(value, L"jit") == 0;
}

static void SaveCoreSetting(const WCHAR *dir, BOOL useJit)
{
    WCHAR iniPath[MAXP];

    JoinPath(iniPath, MAXP, dir, L"launcher.ini");
    WritePrivateProfileStringW(L"launcher", L"core", useJit ? L"jit" : L"static", iniPath);
}

static BOOL IsCisoPath(const WCHAR *path)
{
    const WCHAR *dot = wcsrchr(path, L'.');
    return dot && _wcsicmp(dot, L".ciso") == 0;
}

static BOOL IsSupportedImagePath(const WCHAR *path)
{
    const WCHAR *dot = wcsrchr(path, L'.');
    return dot && (_wcsicmp(dot, L".iso") == 0 || _wcsicmp(dot, L".ciso") == 0);
}

static void SyncActiveImage(void)
{
    CopyString(g_iso, MAXP, g_use_ciso_image ? g_image_ciso : g_image_iso);
}

static void LoadImageSettings(const WCHAR *dir)
{
    WCHAR iniPath[MAXP];
    WCHAR stored[MAXP];
    WCHAR storedCiso[MAXP];
    WCHAR mode[32];

    g_image_iso[0] = L'\0';
    g_image_ciso[0] = L'\0';
    g_use_ciso_image = FALSE;
    JoinPath(iniPath, MAXP, dir, L"launcher.ini");
    GetPrivateProfileStringW(L"launcher", L"iso", L"", stored, MAXP, iniPath);
    if (IsCisoPath(stored))
        CopyString(g_image_ciso, MAXP, stored);
    else
        CopyString(g_image_iso, MAXP, stored);
    GetPrivateProfileStringW(L"launcher", L"ciso", L"", storedCiso, MAXP, iniPath);
    if (storedCiso[0] != L'\0')
        CopyString(g_image_ciso, MAXP, storedCiso);
    GetPrivateProfileStringW(L"launcher", L"image", L"", mode, 32, iniPath);
    if (_wcsicmp(mode, L"ciso") == 0)
        g_use_ciso_image = TRUE;
    else if (_wcsicmp(mode, L"iso") == 0)
        g_use_ciso_image = FALSE;
    else if (IsCisoPath(stored) || g_image_iso[0] == L'\0')
        g_use_ciso_image = g_image_ciso[0] != L'\0';
    if (g_use_ciso_image && g_image_ciso[0] == L'\0' && g_image_iso[0] != L'\0')
        g_use_ciso_image = FALSE;
    if (!g_use_ciso_image && g_image_iso[0] == L'\0' && g_image_ciso[0] != L'\0')
        g_use_ciso_image = TRUE;
    SyncActiveImage();
}

static void SaveImageSettings(const WCHAR *dir)
{
    WCHAR iniPath[MAXP];

    JoinPath(iniPath, MAXP, dir, L"launcher.ini");
    WritePrivateProfileStringW(L"launcher", L"iso",
                               g_image_iso[0] ? g_image_iso : NULL, iniPath);
    WritePrivateProfileStringW(L"launcher", L"ciso",
                               g_image_ciso[0] ? g_image_ciso : NULL, iniPath);
    WritePrivateProfileStringW(L"launcher", L"image",
                               g_use_ciso_image ? L"ciso" : L"iso", iniPath);
}

static void ShowError(HWND owner, const WCHAR *text)
{
    MessageBoxW(owner, text, APP_TITLE, MB_OK | MB_ICONERROR);
}

static void ShowInfo(HWND owner, const WCHAR *text)
{
    MessageBoxW(owner, text, APP_TITLE, MB_OK | MB_ICONINFORMATION);
}

static void ToForwardSlashes(WCHAR *path)
{
    for (; *path; ++path)
    {
        if (*path == L'\\')
            *path = L'/';
    }
}

static void AppendShellSingleQuoted(WCHAR *out, size_t outCount, const WCHAR *text)
{
    const WCHAR *p;
    StringCchCatW(out, outCount, L"'");
    for (p = text; *p; ++p)
    {
        if (*p == L'\'')
        {
            StringCchCatW(out, outCount, L"'\\''");
        }
        else
        {
            WCHAR ch[2];
            ch[0] = *p;
            ch[1] = L'\0';
            StringCchCatW(out, outCount, ch);
        }
    }
    StringCchCatW(out, outCount, L"'");
}

static BOOL DetectGitShell(WCHAR *out, size_t count)
{
    static const WCHAR *const env_names[] = {
        L"ProgramFiles", L"ProgramFiles(x86)", L"ProgramW6432"
    };
    WCHAR base[MAXP];
    WCHAR candidate[MAXP];
    size_t i;

    for (i = 0; i < sizeof(env_names) / sizeof(env_names[0]); ++i)
    {
        if (GetEnvironmentVariableW(env_names[i], base, MAXP) == 0)
            continue;
        StringCchPrintfW(candidate, MAXP, L"%s\\Git\\bin\\sh.exe", base);
        if (FileExists(candidate))
        {
            CopyString(out, count, candidate);
            return TRUE;
        }
    }

    if (GetEnvironmentVariableW(L"LOCALAPPDATA", base, MAXP) > 0)
    {
        StringCchPrintfW(candidate, MAXP, L"%s\\Programs\\Git\\bin\\sh.exe", base);
        if (FileExists(candidate))
        {
            CopyString(out, count, candidate);
            return TRUE;
        }
    }

    if (FileExists(L"C:\\Program Files\\Git\\bin\\sh.exe"))
    {
        CopyString(out, count, L"C:\\Program Files\\Git\\bin\\sh.exe");
        return TRUE;
    }
    if (FileExists(L"C:\\Program Files (x86)\\Git\\bin\\sh.exe"))
    {
        CopyString(out, count, L"C:\\Program Files (x86)\\Git\\bin\\sh.exe");
        return TRUE;
    }
    if (SearchPathW(NULL, L"sh.exe", NULL, (DWORD)count, out, NULL) > 0)
        return TRUE;
    return FALSE;
}

static BOOL DetectPowerShell(WCHAR *out, size_t count)
{
    WCHAR systemDir[MAXP];
    WCHAR candidate[MAXP];

    if (GetEnvironmentVariableW(L"SystemRoot", systemDir, MAXP) > 0)
    {
        StringCchPrintfW(candidate, MAXP,
                         L"%s\\System32\\WindowsPowerShell\\v1.0\\powershell.exe", systemDir);
        if (FileExists(candidate))
        {
            CopyString(out, count, candidate);
            return TRUE;
        }
    }
    if (FileExists(L"C:\\Windows\\System32\\WindowsPowerShell\\v1.0\\powershell.exe"))
    {
        CopyString(out, count, L"C:\\Windows\\System32\\WindowsPowerShell\\v1.0\\powershell.exe");
        return TRUE;
    }
    if (SearchPathW(NULL, L"powershell.exe", NULL, (DWORD)count, out, NULL) > 0)
        return TRUE;
    return FALSE;
}

static void AppendRegistryPath(HKEY root, const WCHAR *subKey, WCHAR *out, size_t outCount)
{
    HKEY key;
    DWORD type = 0;
    DWORD bytes = 32768 * sizeof(WCHAR);
    WCHAR *value = (WCHAR *)malloc(32768 * sizeof(WCHAR));
    WCHAR *expanded = (WCHAR *)malloc(65536 * sizeof(WCHAR));

    if (!value || !expanded)
    {
        free(value);
        free(expanded);
        return;
    }
    value[0] = L'\0';
    if (RegOpenKeyExW(root, subKey, 0, KEY_READ, &key) == ERROR_SUCCESS)
    {
        if (RegQueryValueExW(key, L"Path", NULL, &type, (LPBYTE)value, &bytes) == ERROR_SUCCESS &&
            (type == REG_SZ || type == REG_EXPAND_SZ))
        {
            value[32767] = L'\0';
            if (ExpandEnvironmentStringsW(value, expanded, 65536) > 0)
            {
                if (out[0] != L'\0')
                    StringCchCatW(out, outCount, L";");
                StringCchCatW(out, outCount, expanded);
            }
        }
        RegCloseKey(key);
    }
    free(value);
    free(expanded);
}

/* Reload PATH from the registry so the build can use newly installed tools. */
static void RefreshEnvironmentPath(void)
{
    WCHAR *combined = (WCHAR *)malloc(131072 * sizeof(WCHAR));
    WCHAR local[MAXP];
    WCHAR links[MAXP];
    DWORD attrs;

    if (!combined)
        return;
    combined[0] = L'\0';
    AppendRegistryPath(HKEY_LOCAL_MACHINE,
                       L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment",
                       combined, 131072);
    AppendRegistryPath(HKEY_CURRENT_USER, L"Environment", combined, 131072);
    if (GetEnvironmentVariableW(L"LOCALAPPDATA", local, MAXP) > 0)
    {
        StringCchPrintfW(links, MAXP, L"%s\\Microsoft\\WinGet\\Links", local);
        attrs = GetFileAttributesW(links);
        if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY))
        {
            if (combined[0] != L'\0')
                StringCchCatW(combined, 131072, L";");
            StringCchCatW(combined, 131072, links);
        }
    }
    if (combined[0] != L'\0')
        SetEnvironmentVariableW(L"PATH", combined);
    free(combined);
    SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, (LPARAM)L"Environment",
                        SMTO_ABORTIFHUNG, 5000, NULL);
}

/* Recursively delete a directory tree. Only used on the package Game folder. */
static void DeleteDirectoryTree(const WCHAR *dir)
{
    WCHAR pattern[MAXP];
    WCHAR child[MAXP];
    WIN32_FIND_DATAW data;
    HANDLE find;

    StringCchPrintfW(pattern, MAXP, L"%s\\*", dir);
    find = FindFirstFileW(pattern, &data);
    if (find != INVALID_HANDLE_VALUE)
    {
        do
        {
            if (wcscmp(data.cFileName, L".") == 0 || wcscmp(data.cFileName, L"..") == 0)
                continue;
            StringCchPrintfW(child, MAXP, L"%s\\%s", dir, data.cFileName);
            if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            {
                DeleteDirectoryTree(child);
            }
            else
            {
                SetFileAttributesW(child, FILE_ATTRIBUTE_NORMAL);
                DeleteFileW(child);
            }
        } while (FindNextFileW(find, &data));
        FindClose(find);
    }
    RemoveDirectoryW(dir);
}

static BOOL GetIsoStamp(const WCHAR *isoPath, WCHAR *stamp, size_t count)
{
    HANDLE file;
    LARGE_INTEGER size;
    BY_HANDLE_FILE_INFORMATION info;
    ULARGE_INTEGER writeTime;
    BOOL ok = FALSE;

    file = CreateFileW(isoPath, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                       OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return FALSE;
    if (GetFileSizeEx(file, &size) && GetFileInformationByHandle(file, &info))
    {
        writeTime.LowPart = info.ftLastWriteTime.dwLowDateTime;
        writeTime.HighPart = info.ftLastWriteTime.dwHighDateTime;
        StringCchPrintfW(stamp, count, L"%llu:%llu",
                         (unsigned long long)size.QuadPart,
                         (unsigned long long)writeTime.QuadPart);
        ok = TRUE;
    }
    CloseHandle(file);
    return ok;
}

static BOOL StampMatches(const WCHAR *stampFile, const WCHAR *stamp)
{
    HANDLE file;
    WCHAR stored[128];
    DWORD read = 0;
    BOOL match = FALSE;

    file = CreateFileW(stampFile, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                       NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return FALSE;
    if (GetFileSize(file, NULL) < sizeof(stored) &&
        ReadFile(file, stored, sizeof(stored) - sizeof(WCHAR), &read, NULL) &&
        (read % sizeof(WCHAR)) == 0)
    {
        stored[read / sizeof(WCHAR)] = L'\0';
        match = wcscmp(stored, stamp) == 0;
    }
    CloseHandle(file);
    return match;
}

static void WriteStamp(const WCHAR *stampFile, const WCHAR *stamp)
{
    HANDLE file;
    DWORD written = 0;

    file = CreateFileW(stampFile, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return;
    WriteFile(file, stamp, (DWORD)(wcslen(stamp) * sizeof(WCHAR)), &written, NULL);
    CloseHandle(file);
}

/* Return TRUE if the file is an old controller profile from our auto setup. */
static BOOL ProfileNeedsReset(const WCHAR *path)
{
    char buffer[4096];
    HANDLE file;
    DWORD read = 0;
    BOOL reset = FALSE;

    file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                       OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return FALSE;
    if (ReadFile(file, buffer, sizeof(buffer) - 1, &read, NULL))
    {
        buffer[read] = '\0';
        if (strstr(buffer, "Auto-generated by bfbb-recomp") != NULL)
            reset = TRUE;
    }
    CloseHandle(file);
    return reset;
}

/* Ensure the default keyboard profile exists (same bindings as make run). */
static void EnsureKeyboardProfile(void)
{
    static const char profile[] =
        "[GCPad1]\r\n"
        "Device = DInput/0/Keyboard Mouse\r\n"
        "Buttons/A = `Z`\r\n"
        "Buttons/B = `X`\r\n"
        "Buttons/X = `C`\r\n"
        "Buttons/Y = `V`\r\n"
        "Buttons/Z = `F`\r\n"
        "Buttons/Start = `RETURN`\r\n"
        "Triggers/L = `A`\r\n"
        "Triggers/R = `S`\r\n"
        "D-Pad/Up = `UP`\r\n"
        "D-Pad/Down = `DOWN`\r\n"
        "D-Pad/Left = `LEFT`\r\n"
        "D-Pad/Right = `RIGHT`\r\n"
        "Main Stick/Up = `UP`\r\n"
        "Main Stick/Down = `DOWN`\r\n"
        "Main Stick/Left = `LEFT`\r\n"
        "Main Stick/Right = `RIGHT`\r\n"
        "Main Stick/Calibration = 100.00\r\n"
        "C-Stick/Up = `I`\r\n"
        "C-Stick/Down = `K`\r\n"
        "C-Stick/Left = `J`\r\n"
        "C-Stick/Right = `L`\r\n"
        "C-Stick/Calibration = 100.00\r\n";
    WCHAR local[MAXP];
    WCHAR configDir[MAXP];
    WCHAR iniPath[MAXP];
    HANDLE file;

    if (GetEnvironmentVariableW(L"LOCALAPPDATA", local, MAXP) == 0)
        return;
    StringCchPrintfW(configDir, MAXP, L"%s\\bfbb-recomp\\Config", local);
    StringCchPrintfW(iniPath, MAXP, L"%s\\GCPadNew.ini", configDir);
    if (FileExists(iniPath) && !ProfileNeedsReset(iniPath))
        return;
    SHCreateDirectoryExW(NULL, configDir, NULL);
    file = CreateFileW(iniPath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE)
    {
        DWORD written = 0;
        WriteFile(file, profile, (DWORD)(sizeof(profile) - 1), &written, NULL);
        CloseHandle(file);
    }
}

/* Run a program with hidden console output written to logPath. */
static BOOL RunLogged(const WCHAR *application, WCHAR *commandLine,
                      const WCHAR *workingDir, const WCHAR *logPath,
                      DWORD *exitCode)
{
    SECURITY_ATTRIBUTES sa;
    HANDLE logFile;
    HANDLE nulFile;
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    BOOL ok;
    DWORD code = 1;

    ZeroMemory(&sa, sizeof(sa));
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    logFile = CreateFileW(logPath, GENERIC_WRITE,
                          FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                          CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (logFile == INVALID_HANDLE_VALUE)
        return FALSE;

    nulFile = CreateFileW(L"NUL", GENERIC_READ,
                          FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                          OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = (nulFile != INVALID_HANDLE_VALUE) ? nulFile : NULL;
    si.hStdOutput = logFile;
    si.hStdError = logFile;

    ZeroMemory(&pi, sizeof(pi));
    ok = CreateProcessW(application, commandLine, NULL, NULL, TRUE,
                        CREATE_NO_WINDOW, NULL, workingDir, &si, &pi);
    if (nulFile != INVALID_HANDLE_VALUE)
        CloseHandle(nulFile);

    if (!ok)
    {
        CloseHandle(logFile);
        return FALSE;
    }
    CloseHandle(logFile);
    CloseHandle(pi.hThread);
    WaitForSingleObject(pi.hProcess, INFINITE);
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    if (exitCode)
        *exitCode = code;
    return TRUE;
}

/* ------------------------------------------------------------------------- */
/* Spongebob.exe mode                                                        */
/* ------------------------------------------------------------------------- */

static int RunGameMode(void)
{
    WCHAR dir[MAXP];
    WCHAR runner[MAXP];
    WCHAR module[MAXP];
    WCHAR iso[MAXP];
    WCHAR isoIso[MAXP];
    WCHAR isoCiso[MAXP];
    WCHAR imageName[MAXP];
    WCHAR stampBase[MAXP];
    WCHAR gameDir[MAXP];
    WCHAR dolrecomp[MAXP];
    WCHAR logPath[MAXP];
    WCHAR stamp[MAXP];
    WCHAR stampFile[MAXP];
    WCHAR mainDol[MAXP];
    WCHAR command[MAXP * 4];
    WCHAR message[MAXP];
    BOOL usedCiso = FALSE;
    BOOL haveGame = FALSE;
    DWORD code = 1;

    if (!GetExecutableDirectory(dir, MAXP))
    {
        ShowError(NULL, L"Could not find the Spongebob folder.");
        return 1;
    }
    if (!g_core_from_cmdline)
        g_use_jit = ReadCoreSetting(dir);

    JoinPath(runner, MAXP, dir, L"moderngekko-run.exe");
    JoinPath(module, MAXP, dir, L"gGQPE78_recomp.dll");
    JoinPath(isoIso, MAXP, dir, L"Game.iso");
    JoinPath(isoCiso, MAXP, dir, L"Game.ciso");
    JoinPath(gameDir, MAXP, dir, L"Game");
    JoinPath(dolrecomp, MAXP, dir, L"dolrecomp.exe");
    JoinPath(logPath, MAXP, dir, L"Spongebob.log");
    JoinPath(stampFile, MAXP, gameDir, L"iso-stamp.txt");
    JoinPath(mainDol, MAXP, gameDir, L"sys\\main.dol");

    if (!FileExists(runner) || !FileExists(module))
    {
        ShowError(NULL, L"Game files are missing from the Spongebob folder.\n\nBuild again from launcher.exe.");
        return 1;
    }

    EnsureKeyboardProfile();

    if (!FileExists(isoIso) && !FileExists(isoCiso))
    {
        ShowError(NULL, L"Game.iso or Game.ciso is missing from the Spongebob folder.\n\nBuild again from launcher.exe.");
        return 1;
    }
    if (FileExists(isoIso) && FileExists(isoCiso))
    {
        WCHAR iniPath[MAXP];
        WCHAR imageMode[32];
        JoinPath(iniPath, MAXP, dir, L"launcher.ini");
        GetPrivateProfileStringW(L"launcher", L"image", L"iso", imageMode, 32, iniPath);
        usedCiso = _wcsicmp(imageMode, L"ciso") == 0;
    }
    else
    {
        usedCiso = !FileExists(isoIso);
    }
    CopyString(iso, MAXP, usedCiso ? isoCiso : isoIso);
    CopyString(imageName, MAXP, usedCiso ? L"Game.ciso" : L"Game.iso");

    if (FileExists(iso) && FileExists(mainDol) &&
        GetIsoStamp(iso, stampBase, MAXP))
    {
        StringCchPrintfW(stamp, MAXP, L"%s:%s", stampBase, usedCiso ? L"ciso" : L"iso");
        if (StampMatches(stampFile, stamp))
            haveGame = TRUE;
    }

    if (!haveGame)
    {
        if (!FileExists(dolrecomp))
        {
            ShowError(NULL, L"dolrecomp.exe is missing from the Spongebob folder.\n\nBuild again from launcher.exe.");
            return 1;
        }
        if (!GetIsoStamp(iso, stampBase, MAXP))
        {
            StringCchPrintfW(message, MAXP, L"Could not read %s.", imageName);
            ShowError(NULL, message);
            return 1;
        }
        StringCchPrintfW(stamp, MAXP, L"%s:%s", stampBase, usedCiso ? L"ciso" : L"iso");
        {
            WCHAR prompt[MAXP];
            StringCchPrintfW(prompt, MAXP,
                             L"Spongebob.exe will unpack the game files from %s.\n\n"
                             L"This happens once and can take a moment. Click OK to continue.",
                             imageName);
            if (MessageBoxW(NULL, prompt, APP_TITLE,
                            MB_OKCANCEL | MB_ICONINFORMATION) != IDOK)
            {
                return 0;
            }
        }
        if (FileExists(mainDol))
        {
            WCHAR oldStamp[MAXP];
            JoinPath(oldStamp, MAXP, gameDir, L"iso-stamp.txt");
            DeleteFileW(oldStamp);
        }
        DeleteDirectoryTree(gameDir);

        StringCchPrintfW(command, MAXP * 4, L"\"%s\" extract --native-only \"%s\" \"%s\"",
                         dolrecomp, iso, gameDir);
        if (!RunLogged(dolrecomp, command, dir, logPath, &code) ||
            code != 0 || !FileExists(mainDol))
        {
            StringCchPrintfW(message, MAXP,
                             L"Could not unpack %s.\n\nThe log is here:\n%s",
                             imageName, logPath);
            ShowError(NULL, message);
            return 1;
        }
        WriteStamp(stampFile, stamp);
    }

    /* Use the selected core. The static recompiled module is the default.
       MODERNGEKKO_STATICRECOMP=0 selects the JIT core in moderngekko-run. */
    if (GetEnvironmentVariableW(L"MODERNGEKKO_STATICRECOMP", NULL, 0) == 0)
        SetEnvironmentVariableW(L"MODERNGEKKO_STATICRECOMP", g_use_jit ? L"0" : L"1");

    StringCchPrintfW(command, MAXP * 4, L"\"%s\" --game \"%s\"", runner, gameDir);
    if (!RunLogged(runner, command, dir, logPath, &code))
    {
        ShowError(NULL, L"Could not start moderngekko-run.exe.");
        return 1;
    }
    if (code != 0)
    {
        StringCchPrintfW(message, MAXP,
                         L"The game exited with an error (code %lu).\n\nThe log is here:\n%s",
                         (unsigned long)code, logPath);
        ShowError(NULL, message);
        return 1;
    }
    return 0;
}

/* ------------------------------------------------------------------------- */
/* launcher.exe mode                                                         */
/* ------------------------------------------------------------------------- */

static void UpdateStatusFromLog(const WCHAR *logPath, const WCHAR *label)
{
    WCHAR converted[512];
    WCHAR status[600];
    char buffer[4097];
    DWORD read = 0;
    LARGE_INTEGER size;
    LARGE_INTEGER offset;
    HANDLE file;
    char *lineStart;
    char *end;
    int wideLen;

    file = CreateFileW(logPath, GENERIC_READ,
                       FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                       OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return;
    if (!GetFileSizeEx(file, &size) || size.QuadPart <= 0)
    {
        CloseHandle(file);
        return;
    }
    offset.QuadPart = size.QuadPart > 4096 ? size.QuadPart - 4096 : 0;
    SetFilePointerEx(file, offset, NULL, FILE_BEGIN);
    if (!ReadFile(file, buffer, sizeof(buffer) - 1, &read, NULL))
    {
        CloseHandle(file);
        return;
    }
    CloseHandle(file);
    buffer[read] = '\0';

    end = buffer + read;
    while (end > buffer && (end[-1] == '\n' || end[-1] == '\r' || end[-1] == ' '))
        --end;
    *end = '\0';
    lineStart = end;
    while (lineStart > buffer && lineStart[-1] != '\n' && lineStart[-1] != '\r')
        --lineStart;
    if (*lineStart == '\0')
        return;

    wideLen = MultiByteToWideChar(CP_UTF8, 0, lineStart, -1, converted, 512);
    if (wideLen <= 0)
        wideLen = MultiByteToWideChar(CP_ACP, 0, lineStart, -1, converted, 512);
    if (wideLen <= 0)
        return;
    if (wcslen(converted) > 90)
        converted[90] = L'\0';

    StringCchPrintfW(status, 600, L"%s: %s", label, converted);
    if (wcscmp(status, g_lastStatus) != 0)
    {
        CopyString(g_lastStatus, 512, status);
        SetWindowTextW(g_status, status);
    }
}

static void OpenLogFile(const WCHAR *path)
{
    WCHAR params[MAXP + 2];
    StringCchPrintfW(params, MAXP + 2, L"\"%s\"", path);
    ShellExecuteW(g_hwnd, L"open", L"notepad.exe", params, NULL, SW_SHOWNORMAL);
}

static void FinishBuild(DWORD code)
{
    WCHAR packageExe[MAXP];
    WCHAR message[MAXP];

    KillTimer(g_hwnd, TIMER_BUILD);
    if (g_buildProcess)
    {
        CloseHandle(g_buildProcess);
        g_buildProcess = NULL;
    }
    g_building = FALSE;
    EnableWindow(g_btnSelect, TRUE);
    EnableWindow(g_btnBuild, TRUE);
    EnableWindow(g_btnPlay, TRUE);
    EnableWindow(g_btnInstall, TRUE);

    JoinPath(packageExe, MAXP, g_root, L"Spongebob\\Spongebob.exe");
    if (code == 0 && FileExists(packageExe))
    {
        SetWindowTextW(g_status, L"Build complete. Click Play to start the game.");
        StringCchPrintfW(message, MAXP,
                         L"Build complete.\n\nSpongebob.exe and the disc image are in:\n%s\\Spongebob\n\n"
                         L"Click Play to start the game.", g_root);
        ShowInfo(g_hwnd, message);
        SetFocus(g_btnPlay);
    }
    else
    {
        SetWindowTextW(g_status, L"Build failed. See launcher-build.log for details.");
        StringCchPrintfW(message, MAXP,
                         L"Build failed (exit code %lu).\n\nBuild log:\n%s\n\n"
                         L"Do you want to open the log?",
                         (unsigned long)code, g_logPath);
        if (MessageBoxW(g_hwnd, message, APP_TITLE, MB_YESNO | MB_ICONERROR) == IDYES)
            OpenLogFile(g_logPath);
    }
}

static void StartBuild(void)
{
    WCHAR shPath[MAXP];
    WCHAR rootSlash[MAXP];
    WCHAR isoSlash[MAXP];
    WCHAR script[MAXP];
    WCHAR command[32768];
    SECURITY_ATTRIBUTES sa;
    HANDLE logFile;
    HANDLE nulFile;
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    BOOL ok;

    if (g_iso[0] == L'\0' || !FileExists(g_iso))
    {
        ShowError(g_hwnd, g_use_ciso_image ? L"Select your SpongeBob CISO first."
                                           : L"Select your SpongeBob ISO first.");
        return;
    }
    if (!IsSupportedImagePath(g_iso))
    {
        ShowError(g_hwnd, L"Select a .iso or .ciso disc image.");
        return;
    }
    if (!DetectGitShell(shPath, MAXP))
    {
        ShowError(g_hwnd, L"Git Bash was not found.\n\nInstall Git for Windows and try again.");
        return;
    }

    CopyString(rootSlash, MAXP, g_root);
    CopyString(isoSlash, MAXP, g_iso);
    ToForwardSlashes(rootSlash);
    ToForwardSlashes(isoSlash);
    StringCchPrintfW(script, MAXP, L"%s/scripts/launcher-build.sh", rootSlash);

    StringCchCopyW(command, 32768, L"\"");
    StringCchCatW(command, 32768, shPath);
    StringCchCatW(command, 32768, L"\" -lc \"sh ");
    AppendShellSingleQuoted(command, 32768, script);
    StringCchCatW(command, 32768, L" ");
    AppendShellSingleQuoted(command, 32768, isoSlash);
    StringCchCatW(command, 32768, L"\"");

    ZeroMemory(&sa, sizeof(sa));
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    logFile = CreateFileW(g_logPath, GENERIC_WRITE,
                          FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                          CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (logFile == INVALID_HANDLE_VALUE)
    {
        ShowError(g_hwnd, L"Could not create launcher-build.log.");
        return;
    }
    nulFile = CreateFileW(L"NUL", GENERIC_READ,
                          FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                          OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = (nulFile != INVALID_HANDLE_VALUE) ? nulFile : NULL;
    si.hStdOutput = logFile;
    si.hStdError = logFile;

    ZeroMemory(&pi, sizeof(pi));
    ok = CreateProcessW(shPath, command, NULL, NULL, TRUE,
                        CREATE_NO_WINDOW, NULL, g_root, &si, &pi);
    if (nulFile != INVALID_HANDLE_VALUE)
        CloseHandle(nulFile);
    CloseHandle(logFile);
    if (!ok)
    {
        ShowError(g_hwnd, L"Could not start Git Bash to run the build.");
        return;
    }

    CloseHandle(pi.hThread);
    g_buildProcess = pi.hProcess;
    g_building = TRUE;
    g_lastStatus[0] = L'\0';
    EnableWindow(g_btnSelect, FALSE);
    EnableWindow(g_btnBuild, FALSE);
    EnableWindow(g_btnPlay, FALSE);
    EnableWindow(g_btnInstall, FALSE);
    SetWindowTextW(g_status, L"Building Spongebob.exe. This can take several minutes.");
    SetTimer(g_hwnd, TIMER_BUILD, 300, NULL);
}

static void FinishInstall(DWORD code)
{
    WCHAR message[MAXP];

    KillTimer(g_hwnd, TIMER_INSTALL);
    if (g_installProcess)
    {
        CloseHandle(g_installProcess);
        g_installProcess = NULL;
    }
    g_installing = FALSE;
    EnableWindow(g_btnSelect, TRUE);
    EnableWindow(g_btnBuild, TRUE);
    EnableWindow(g_btnPlay, TRUE);
    EnableWindow(g_btnInstall, TRUE);
    RefreshEnvironmentPath();

    if (code == 0)
    {
        SetWindowTextW(g_status, L"Requirements installed. You can now select your ISO and click Build.");
        ShowInfo(g_hwnd, L"Requirements installed.\n\nYou can now select your ISO and click Build.");
    }
    else
    {
        SetWindowTextW(g_status, L"Requirement install failed. See launcher-install.log.");
        StringCchPrintfW(message, MAXP,
                         L"Requirement install failed (exit code %lu).\n\nInstall log:\n%s\n\n"
                         L"Do you want to open the log?",
                         (unsigned long)code, g_installLogPath);
        if (MessageBoxW(g_hwnd, message, APP_TITLE, MB_YESNO | MB_ICONERROR) == IDYES)
            OpenLogFile(g_installLogPath);
    }
}

static void StartInstallRequirements(void)
{
    WCHAR psPath[MAXP];
    WCHAR script[MAXP];
    WCHAR command[MAXP * 4];
    SECURITY_ATTRIBUTES sa;
    HANDLE logFile;
    HANDLE nulFile;
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    BOOL ok;

    if (g_building || g_installing)
        return;
    if (!DetectPowerShell(psPath, MAXP))
    {
        ShowError(g_hwnd, L"Windows PowerShell was not found.");
        return;
    }
    JoinPath(script, MAXP, g_root, L"scripts\\install-requirements.ps1");
    if (!FileExists(script))
    {
        ShowError(g_hwnd, L"scripts\\install-requirements.ps1 was not found.\n\nRun git pull, then try again.");
        return;
    }
    if (MessageBoxW(g_hwnd,
                    L"Install the build requirements with winget?\n\n"
                    L"This installs Git, Python 3, CMake, Ninja, GNU Make, and Visual Studio 2022 Build Tools with C++.\n\n"
                    L"Visual Studio is large and can take 10-20 minutes. Windows may show permission prompts.\n\n"
                    L"Continue?",
                    APP_TITLE, MB_OKCANCEL | MB_ICONINFORMATION) != IDOK)
        return;

    StringCchPrintfW(g_installLogPath, MAXP, L"%s\\launcher-install.log", g_root);
    ZeroMemory(&sa, sizeof(sa));
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    logFile = CreateFileW(g_installLogPath, GENERIC_WRITE,
                          FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                          CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (logFile == INVALID_HANDLE_VALUE)
    {
        ShowError(g_hwnd, L"Could not create launcher-install.log.");
        return;
    }
    nulFile = CreateFileW(L"NUL", GENERIC_READ,
                          FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                          OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = (nulFile != INVALID_HANDLE_VALUE) ? nulFile : NULL;
    si.hStdOutput = logFile;
    si.hStdError = logFile;

    StringCchPrintfW(command, MAXP * 4,
                     L"\"%s\" -NoLogo -NoProfile -ExecutionPolicy Bypass -File \"%s\"",
                     psPath, script);
    ZeroMemory(&pi, sizeof(pi));
    ok = CreateProcessW(psPath, command, NULL, NULL, TRUE,
                        CREATE_NO_WINDOW, NULL, g_root, &si, &pi);
    if (nulFile != INVALID_HANDLE_VALUE)
        CloseHandle(nulFile);
    CloseHandle(logFile);
    if (!ok)
    {
        ShowError(g_hwnd, L"Could not start the requirements install.");
        return;
    }

    CloseHandle(pi.hThread);
    g_installProcess = pi.hProcess;
    g_installing = TRUE;
    g_lastStatus[0] = L'\0';
    EnableWindow(g_btnSelect, FALSE);
    EnableWindow(g_btnBuild, FALSE);
    EnableWindow(g_btnPlay, FALSE);
    EnableWindow(g_btnInstall, FALSE);
    SetWindowTextW(g_status, L"Installing requirements. Visual Studio Build Tools can take 10-20 minutes.");
    SetTimer(g_hwnd, TIMER_INSTALL, 300, NULL);
}

static BOOL PackageExists(void)
{
    WCHAR path[MAXP];
    JoinPath(path, MAXP, g_root, L"Spongebob\\Spongebob.exe");
    return FileExists(path);
}

static void UpdateIsoLabel(void)
{
    if (g_iso[0] != L'\0' && FileExists(g_iso))
        SetWindowTextW(g_isoLabel, g_iso);
    else
        SetWindowTextW(g_isoLabel, g_use_ciso_image ? L"No CISO selected yet."
                                                     : L"No ISO selected yet.");
}

static void RefreshReadyStatus(void)
{
    if (g_building)
        return;
    if (PackageExists())
        SetWindowTextW(g_status, L"Ready. Click Play to start the game.");
    else if (g_iso[0] != L'\0' && FileExists(g_iso))
        SetWindowTextW(g_status, g_use_ciso_image
                                   ? L"CISO selected. Click Build to create Spongebob.exe."
                                   : L"ISO selected. Click Build to create Spongebob.exe.");
    else
        SetWindowTextW(g_status, L"Select your SpongeBob ISO or CISO to begin.");
}

static void SelectImageFormat(BOOL useCiso)
{
    g_use_ciso_image = useCiso;
    SyncActiveImage();
    SaveImageSettings(g_root);
    CheckDlgButton(g_hwnd, IDC_IMAGE_ISO, g_use_ciso_image ? BST_UNCHECKED : BST_CHECKED);
    CheckDlgButton(g_hwnd, IDC_IMAGE_CISO, g_use_ciso_image ? BST_CHECKED : BST_UNCHECKED);
    UpdateIsoLabel();
    RefreshReadyStatus();
}

static void SelectIso(void)
{
    OPENFILENAMEW ofn;
    WCHAR file[MAXP];
    WCHAR initialDir[MAXP];
    const WCHAR *basePath;

    file[0] = L'\0';
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hwnd;
    ofn.lpstrFilter = g_use_ciso_image
                          ? L"CISO disc image (*.ciso)\0*.ciso\0All files (*.*)\0*.*\0"
                          : L"GameCube disc image (*.iso)\0*.iso\0All files (*.*)\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAXP;
    ofn.lpstrTitle = g_use_ciso_image
                         ? L"Select your Battle for Bikini Bottom CISO"
                         : L"Select your Battle for Bikini Bottom ISO";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;

    initialDir[0] = L'\0';
    basePath = g_iso[0] != L'\0' ? g_iso
                                 : (g_use_ciso_image ? g_image_iso : g_image_ciso);
    if (basePath[0] != L'\0')
    {
        WCHAR *slash = wcsrchr(basePath, L'\\');
        if (slash)
        {
            size_t len = (size_t)(slash - basePath);
            if (len < MAXP)
            {
                wcsncpy(initialDir, basePath, len);
                initialDir[len] = L'\0';
                ofn.lpstrInitialDir = initialDir;
            }
        }
    }

    if (!GetOpenFileNameW(&ofn))
        return;
    if (!IsSupportedImagePath(file))
    {
        ShowError(g_hwnd, L"Pick a .iso or .ciso disc image.");
        return;
    }

    if (IsCisoPath(file))
    {
        CopyString(g_image_ciso, MAXP, file);
        g_use_ciso_image = TRUE;
    }
    else
    {
        CopyString(g_image_iso, MAXP, file);
        g_use_ciso_image = FALSE;
    }
    SyncActiveImage();
    SaveImageSettings(g_root);
    CheckDlgButton(g_hwnd, IDC_IMAGE_ISO, g_use_ciso_image ? BST_UNCHECKED : BST_CHECKED);
    CheckDlgButton(g_hwnd, IDC_IMAGE_CISO, g_use_ciso_image ? BST_CHECKED : BST_UNCHECKED);
    UpdateIsoLabel();
    SetWindowTextW(g_status, g_use_ciso_image
                                ? L"CISO selected. Click Build to create Spongebob.exe."
                                : L"ISO selected. Click Build to create Spongebob.exe.");
}

static void PlayGame(void)
{
    WCHAR packageDir[MAXP];
    WCHAR packageExe[MAXP];
    HINSTANCE result;

    JoinPath(packageDir, MAXP, g_root, L"Spongebob");
    JoinPath(packageExe, MAXP, g_root, L"Spongebob\\Spongebob.exe");
    if (!FileExists(packageExe))
    {
        ShowError(g_hwnd, L"There is no Spongebob.exe yet.\n\nSelect your ISO, then click Build first.");
        return;
    }
    SetEnvironmentVariableW(L"MODERNGEKKO_STATICRECOMP", g_use_jit ? L"0" : L"1");
    result = ShellExecuteW(g_hwnd, L"open", packageExe,
                           g_use_jit ? L"--play --jit" : L"--play --static",
                           packageDir, SW_SHOWNORMAL);
    if ((INT_PTR)result <= 32)
        ShowError(g_hwnd, L"Could not start Spongebob.exe.");
}

static void OpenControlsSetup(HWND owner)
{
    WCHAR localRunner[MAXP];
    WCHAR rootRunner[MAXP];
    WCHAR packageRunner[MAXP];
    WCHAR packageDir[MAXP];
    WCHAR command[MAXP * 2 + 64];
    const WCHAR *runner = NULL;
    const WCHAR *workDir = g_root;
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;

    JoinPath(localRunner, MAXP, g_root, L"moderngekko-run.exe");
    JoinPath(rootRunner, MAXP, g_root, L"lib\\ModernGekko\\build\\moderngekko-run.exe");
    JoinPath(packageRunner, MAXP, g_root, L"Spongebob\\moderngekko-run.exe");
    JoinPath(packageDir, MAXP, g_root, L"Spongebob");
    if (FileExists(localRunner))
    {
        runner = localRunner;
    }
    else if (FileExists(rootRunner))
    {
        runner = rootRunner;
    }
    else if (FileExists(packageRunner))
    {
        runner = packageRunner;
        workDir = packageDir;
    }
    else
    {
        ShowError(owner, L"Controls setup needs the game tools.\n\nClick Build first.");
        return;
    }

    StringCchPrintfW(command, MAXP * 2 + 64, L"\"%s\" --configure-controls", runner);
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    ZeroMemory(&pi, sizeof(pi));
    if (!CreateProcessW(runner, command, NULL, NULL, FALSE, CREATE_NO_WINDOW,
                        NULL, workDir, &si, &pi))
    {
        ShowError(owner, L"Could not start the controls setup.");
        return;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
}

static HWND MakeStatic(HWND parent, const WCHAR *text, int x, int y, int w, int h,
                       HFONT font, DWORD style)
{
    HWND control = CreateWindowExW(0, L"STATIC", text,
                                   WS_CHILD | WS_VISIBLE | style,
                                   S(x), S(y), S(w), S(h),
                                   parent, NULL, g_instance, NULL);
    SendMessageW(control, WM_SETFONT, (WPARAM)font, TRUE);
    return control;
}

static HWND MakeButton(HWND parent, const WCHAR *text, int id, int x, int y, int w, int h,
                       DWORD style)
{
    HWND control = CreateWindowExW(0, L"BUTTON", text,
                                   WS_CHILD | WS_VISIBLE | WS_TABSTOP | style,
                                   S(x), S(y), S(w), S(h),
                                   parent, (HMENU)(INT_PTR)id, g_instance, NULL);
    SendMessageW(control, WM_SETFONT, (WPARAM)g_fontBold, TRUE);
    return control;
}

static HFONT MakeFont(int points, int weight, const WCHAR *face)
{
    return CreateFontW(-MulDiv(points, g_dpi, 72), 0, 0, 0, weight, FALSE, FALSE, FALSE,
                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                       CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
}

static void CreateControls(HWND hwnd)
{
    g_fontTitle = MakeFont(20, FW_SEMIBOLD, L"Segoe UI");
    g_fontSubtitle = MakeFont(10, FW_NORMAL, L"Segoe UI");
    g_fontNormal = MakeFont(10, FW_NORMAL, L"Segoe UI");
    g_fontBold = MakeFont(10, FW_SEMIBOLD, L"Segoe UI");
    g_fontSmall = MakeFont(9, FW_NORMAL, L"Segoe UI");

    MakeStatic(hwnd, L"Battle for Bikini Bottom", 28, 22, 604, 36, g_fontTitle, SS_LEFT | SS_SIMPLE);
    MakeStatic(hwnd, L"Static recompilation launcher", 28, 60, 604, 20, g_fontSubtitle, SS_LEFT | SS_SIMPLE);
    MakeStatic(hwnd, L"Selected disc image (ISO or CISO)", 28, 104, 360, 20,
               g_fontBold, SS_LEFT | SS_SIMPLE);
    MakeButton(hwnd, L"ISO (.iso)", IDC_IMAGE_ISO, 396, 100, 110, 28,
               BS_AUTORADIOBUTTON | WS_GROUP);
    MakeButton(hwnd, L"CISO (.ciso)", IDC_IMAGE_CISO, 506, 100, 126, 28,
               BS_AUTORADIOBUTTON);
    g_isoLabel = MakeStatic(hwnd, L"No disc image selected yet.", 28, 128, 604, 46,
                            g_fontNormal, SS_LEFT);

    g_btnSelect = MakeButton(hwnd, L"Select Image...", IDC_SELECT_ISO, 28, 196, 150, 38, BS_PUSHBUTTON);
    g_btnBuild = MakeButton(hwnd, L"Build", IDC_BUILD, 190, 196, 110, 38, BS_PUSHBUTTON);
    MakeButton(hwnd, L"Controls...", IDC_CONTROLS, 312, 196, 120, 38, BS_PUSHBUTTON);
    g_btnPlay = MakeButton(hwnd, L"Play", IDC_PLAY, 470, 196, 162, 38, BS_DEFPUSHBUTTON);

    g_status = MakeStatic(hwnd, L"Select your SpongeBob ISO or CISO to begin.", 28, 254, 604, 22,
                          g_fontNormal, SS_LEFT | SS_ENDELLIPSIS);
    MakeStatic(hwnd, L"First build unpacks the disc, builds the game, and saves Spongebob.exe with Game.iso or Game.ciso.",
               28, 282, 604, 20, g_fontSmall, SS_LEFT | SS_SIMPLE);

    g_btnInstall = MakeButton(hwnd, L"Install Requirements", IDC_INSTALL, 28, 312, 220, 36, BS_PUSHBUTTON);
    MakeStatic(hwnd, L"Installs Git, Python 3, CMake, Ninja, GNU Make, and the Visual Studio C++ build tools.",
               262, 314, 370, 34, g_fontSmall, SS_LEFT);

    MakeStatic(hwnd, L"Game core (CPU)", 28, 370, 604, 20, g_fontBold, SS_LEFT | SS_SIMPLE);
    MakeButton(hwnd, L"Static recompiled module", IDC_CORE_STATIC, 28, 394, 250, 28,
               BS_AUTORADIOBUTTON | WS_GROUP);
    MakeButton(hwnd, L"JIT core", IDC_CORE_JIT, 300, 394, 160, 28, BS_AUTORADIOBUTTON);
    MakeStatic(hwnd, L"Static is the default. JIT can be faster at higher resolution.",
               28, 432, 604, 20, g_fontSmall, SS_LEFT | SS_SIMPLE);

    LoadImageSettings(g_root);
    g_use_jit = ReadCoreSetting(g_root);
    CheckDlgButton(hwnd, IDC_IMAGE_ISO, g_use_ciso_image ? BST_UNCHECKED : BST_CHECKED);
    CheckDlgButton(hwnd, IDC_IMAGE_CISO, g_use_ciso_image ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hwnd, IDC_CORE_STATIC, g_use_jit ? BST_UNCHECKED : BST_CHECKED);
    CheckDlgButton(hwnd, IDC_CORE_JIT, g_use_jit ? BST_CHECKED : BST_UNCHECKED);
    UpdateIsoLabel();
    RefreshReadyStatus();
    SetFocus(g_iso[0] != L'\0' ? g_btnPlay : g_btnSelect);
}

static LRESULT CALLBACK PackageWndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
    case WM_CREATE:
        g_fontTitle = MakeFont(20, FW_SEMIBOLD, L"Segoe UI");
        g_fontSubtitle = MakeFont(10, FW_NORMAL, L"Segoe UI");
        g_fontNormal = MakeFont(10, FW_NORMAL, L"Segoe UI");
        g_fontBold = MakeFont(10, FW_SEMIBOLD, L"Segoe UI");
        MakeStatic(hwnd, L"Battle for Bikini Bottom", 24, 18, 412, 34,
                   g_fontTitle, SS_LEFT | SS_SIMPLE);
        MakeStatic(hwnd, L"Play the game or set up your keyboard and controller.",
                   24, 54, 412, 20, g_fontNormal, SS_LEFT | SS_SIMPLE);
        MakeButton(hwnd, L"Play", IDC_PACKAGE_PLAY, 24, 88, 140, 40, BS_DEFPUSHBUTTON);
        MakeButton(hwnd, L"Controls...", IDC_PACKAGE_CONTROLS, 176, 88, 140, 40, BS_PUSHBUTTON);
        MakeButton(hwnd, L"Close", IDCANCEL, 328, 88, 100, 40, BS_PUSHBUTTON);
        MakeStatic(hwnd, L"Game core (CPU)", 24, 148, 412, 20, g_fontBold, SS_LEFT | SS_SIMPLE);
        MakeButton(hwnd, L"Static recompiled module", IDC_PACKAGE_CORE_STATIC, 24, 172, 220, 28,
                   BS_AUTORADIOBUTTON | WS_GROUP);
        MakeButton(hwnd, L"JIT core", IDC_PACKAGE_CORE_JIT, 256, 172, 150, 28,
                   BS_AUTORADIOBUTTON);
        CheckDlgButton(hwnd, IDC_PACKAGE_CORE_STATIC,
                       g_use_jit ? BST_UNCHECKED : BST_CHECKED);
        CheckDlgButton(hwnd, IDC_PACKAGE_CORE_JIT,
                       g_use_jit ? BST_CHECKED : BST_UNCHECKED);
        return 0;

    case WM_CTLCOLORSTATIC:
        SetBkMode((HDC)wParam, TRANSPARENT);
        SetTextColor((HDC)wParam, RGB(32, 36, 44));
        return (LRESULT)g_bgBrush;

    case WM_COMMAND:
        if (HIWORD(wParam) == BN_CLICKED)
        {
            switch (LOWORD(wParam))
            {
            case IDC_PACKAGE_PLAY:
                ShowWindow(hwnd, SW_HIDE);
                RunGameMode();
                DestroyWindow(hwnd);
                break;
            case IDC_PACKAGE_CONTROLS:
                OpenControlsSetup(hwnd);
                break;
            case IDC_PACKAGE_CORE_STATIC:
            case IDC_PACKAGE_CORE_JIT:
                g_use_jit = (LOWORD(wParam) == IDC_PACKAGE_CORE_JIT);
                SaveCoreSetting(g_root, g_use_jit);
                break;
            case IDCANCEL:
                DestroyWindow(hwnd);
                break;
            default:
                break;
            }
        }
        return 0;

    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        DeleteObject(g_fontTitle);
        DeleteObject(g_fontSubtitle);
        DeleteObject(g_fontNormal);
        DeleteObject(g_fontBold);
        PostQuitMessage(0);
        return 0;

    default:
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
}

static int RunPackageMenu(HINSTANCE instance)
{
    WNDCLASSEXW wc;
    HDC screen;
    RECT rc;
    RECT workArea;
    int width;
    int height;
    int x;
    int y;
    HWND hwnd;
    MSG msg;

    g_instance = instance;
    screen = GetDC(NULL);
    if (screen)
    {
        g_dpi = GetDeviceCaps(screen, LOGPIXELSX);
        if (g_dpi <= 0)
            g_dpi = 96;
        ReleaseDC(NULL, screen);
    }
    g_bgColor = RGB(247, 248, 250);
    g_bgBrush = CreateSolidBrush(g_bgColor);
    if (!GetExecutableDirectory(g_root, MAXP))
        return 1;
    g_use_jit = ReadCoreSetting(g_root);

    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = PackageWndProc;
    wc.hInstance = instance;
    wc.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = g_bgBrush;
    wc.lpszClassName = L"BFBBPackageMenu";
    if (!RegisterClassExW(&wc))
        return 1;

    rc.left = 0;
    rc.top = 0;
    rc.right = S(460);
    rc.bottom = S(230);
    AdjustWindowRectEx(&rc, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, FALSE, 0);
    width = rc.right - rc.left;
    height = rc.bottom - rc.top;

    ZeroMemory(&workArea, sizeof(workArea));
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);
    x = workArea.left + ((workArea.right - workArea.left) - width) / 2;
    y = workArea.top + ((workArea.bottom - workArea.top) - height) / 2;

    hwnd = CreateWindowExW(0, wc.lpszClassName, APP_TITLE,
                           WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
                           x, y, width, height, NULL, NULL, instance, NULL);
    if (!hwnd)
        return 1;

    ShowWindow(hwnd, SW_SHOWNORMAL);
    UpdateWindow(hwnd);

    while (GetMessageW(&msg, NULL, 0, 0) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    DeleteObject(g_bgBrush);
    return (int)msg.wParam;
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
    case WM_CREATE:
        g_hwnd = hwnd;
        CreateControls(hwnd);
        return 0;

    case WM_CTLCOLORSTATIC:
        SetBkMode((HDC)wParam, TRANSPARENT);
        SetTextColor((HDC)wParam, RGB(32, 36, 44));
        return (LRESULT)g_bgBrush;

    case WM_COMMAND:
        if (HIWORD(wParam) == BN_CLICKED)
        {
            switch (LOWORD(wParam))
            {
            case IDC_SELECT_ISO:
                SelectIso();
                break;
            case IDC_IMAGE_ISO:
                SelectImageFormat(FALSE);
                break;
            case IDC_IMAGE_CISO:
                SelectImageFormat(TRUE);
                break;
            case IDC_BUILD:
                StartBuild();
                break;
            case IDC_CONTROLS:
                OpenControlsSetup(hwnd);
                break;
            case IDC_INSTALL:
                StartInstallRequirements();
                break;
            case IDC_CORE_STATIC:
            case IDC_CORE_JIT:
                g_use_jit = (LOWORD(wParam) == IDC_CORE_JIT);
                SaveCoreSetting(g_root, g_use_jit);
                break;
            case IDC_PLAY:
                PlayGame();
                break;
            default:
                break;
            }
        }
        return 0;

    case WM_TIMER:
        if (wParam == TIMER_BUILD && g_buildProcess)
        {
            DWORD code = STILL_ACTIVE;
            if (GetExitCodeProcess(g_buildProcess, &code) && code == STILL_ACTIVE)
                UpdateStatusFromLog(g_logPath, L"Building");
            else
                FinishBuild(code);
        }
        else if (wParam == TIMER_INSTALL && g_installProcess)
        {
            DWORD code = STILL_ACTIVE;
            if (GetExitCodeProcess(g_installProcess, &code) && code == STILL_ACTIVE)
                UpdateStatusFromLog(g_installLogPath, L"Installing");
            else
                FinishInstall(code);
        }
        return 0;

    case WM_CLOSE:
        if (g_building)
        {
            ShowInfo(hwnd, L"A build is still running.\n\nWait for it to finish, then close the launcher.");
            return 0;
        }
        if (g_installing)
        {
            ShowInfo(hwnd, L"Requirements are still installing.\n\nWait for the install to finish, then close the launcher.");
            return 0;
        }
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        if (g_buildProcess)
        {
            CloseHandle(g_buildProcess);
            g_buildProcess = NULL;
        }
        if (g_installProcess)
        {
            CloseHandle(g_installProcess);
            g_installProcess = NULL;
        }
        DeleteObject(g_fontTitle);
        DeleteObject(g_fontSubtitle);
        DeleteObject(g_fontNormal);
        DeleteObject(g_fontBold);
        DeleteObject(g_fontSmall);
        PostQuitMessage(0);
        return 0;

    default:
        return DefWindowProcW(hwnd, message, wParam, lParam);
    }
}

static int RunLauncher(HINSTANCE instance)
{
    WNDCLASSEXW wc;
    HDC screen;
    RECT rc;
    RECT workArea;
    int width;
    int height;
    int x;
    int y;
    HWND hwnd;
    MSG msg;

    g_instance = instance;
    screen = GetDC(NULL);
    if (screen)
    {
        g_dpi = GetDeviceCaps(screen, LOGPIXELSX);
        if (g_dpi <= 0)
            g_dpi = 96;
        ReleaseDC(NULL, screen);
    }
    g_bgColor = RGB(247, 248, 250);
    g_bgBrush = CreateSolidBrush(g_bgColor);

    if (!GetExecutableDirectory(g_root, MAXP))
        return 1;
    StringCchPrintfW(g_logPath, MAXP, L"%s\\launcher-build.log", g_root);
    LoadImageSettings(g_root);

    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = instance;
    wc.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = g_bgBrush;
    wc.lpszClassName = L"BFBBLauncherWindow";
    if (!RegisterClassExW(&wc))
        return 1;

    rc.left = 0;
    rc.top = 0;
    rc.right = S(660);
    rc.bottom = S(462);
    AdjustWindowRectEx(&rc, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE, 0);
    width = rc.right - rc.left;
    height = rc.bottom - rc.top;

    ZeroMemory(&workArea, sizeof(workArea));
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);
    x = workArea.left + ((workArea.right - workArea.left) - width) / 2;
    y = workArea.top + ((workArea.bottom - workArea.top) - height) / 2;

    hwnd = CreateWindowExW(0, wc.lpszClassName, APP_TITLE,
                           WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                           x, y, width, height, NULL, NULL, instance, NULL);
    if (!hwnd)
        return 1;

    ShowWindow(hwnd, SW_SHOWNORMAL);
    UpdateWindow(hwnd);

    while (GetMessageW(&msg, NULL, 0, 0) > 0)
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    DeleteObject(g_bgBrush);
    return (int)msg.wParam;
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR commandLine, int show)
{
    WCHAR exePath[MAXP];
    const WCHAR *name;

    (void)previous;
    (void)commandLine;
    (void)show;

    if (GetModuleFileNameW(NULL, exePath, MAXP) > 0)
    {
        name = wcsrchr(exePath, L'\\');
        name = name ? name + 1 : exePath;
        if (_wcsicmp(name, L"Spongebob.exe") == 0)
        {
            BOOL playDirect = FALSE;
            int argc = 0;
            LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
            if (argv)
            {
                int i;
                for (i = 1; i < argc; ++i)
                {
                    if (wcscmp(argv[i], L"--play") == 0)
                        playDirect = TRUE;
                    else if (wcscmp(argv[i], L"--jit") == 0)
                    {
                        g_use_jit = TRUE;
                        g_core_from_cmdline = TRUE;
                    }
                    else if (wcscmp(argv[i], L"--static") == 0)
                    {
                        g_use_jit = FALSE;
                        g_core_from_cmdline = TRUE;
                    }
                }
                LocalFree(argv);
            }
            if (playDirect)
                return RunGameMode();
            SetProcessDPIAware();
            return RunPackageMenu(instance);
        }
    }
    SetProcessDPIAware();
    return RunLauncher(instance);
}
