#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <mstcpip.h>
#include <TlHelp32.h>
#include "tcp_client.h"

#include <thread>
#include <queue>
#include <deque>
#include <chrono>
#include <sstream>
#include <vector>
#include <cstdio>
#include <cstring>

#pragma comment(lib, "ws2_32.lib")

#ifdef s_host
#undef s_host
#endif

namespace ControllerTcp {

    struct OutboundCommand {
        uint32_t seq;
        uint16_t cmd;
        KctpCmdPayload payload;
        std::chrono::steady_clock::time_point sent_time;
    };

    static std::atomic<bool> s_initialized(false);
    static std::atomic<bool> s_stop_requested(false);
    static std::atomic<State> s_state(State::Disconnected);
    static std::atomic<BackendProtocol> s_protocol(BackendProtocol::Unknown);
    static std::atomic<bool> s_auto_reconnect(true);
    static std::atomic<bool> s_inject_requested(false);
    static std::atomic<bool> s_link_ok(true);

    static std::string s_target_ip = "127.0.0.1";
    static int s_port = KCTP_DEFAULT_PORT;
    static std::mutex s_conn_mutex;

    // Owned by the worker thread. The UI thread only calls shutdown() on it
    // while holding s_socket_mutex; it never closes the handle itself.
    static SOCKET s_socket = INVALID_SOCKET;
    static std::mutex s_socket_mutex;
    static std::thread s_worker_thread;

    static ULONGLONG s_last_inject_ms = 0;
    static ULONGLONG s_last_wait_log_ms = 0;
    static std::atomic<int>  s_connect_attempt(0);   // retry counter per Connect() call
    static std::atomic<bool> s_inject_done(false);   // ADB inject ran this connect session

    static std::mutex s_queue_mutex;
    static std::queue<OutboundCommand> s_outbound_queue;
    static std::atomic<uint32_t> s_seq_counter(1);

    static std::mutex s_log_mutex;
    static std::deque<StatusLog> s_status_logs;
    static std::string s_last_message = "Ready to connect directly to libamithcore.so";
    static std::atomic<int> s_ping_ms(-1);
    static std::atomic<int> s_active_port(0);

    static void AddLog(uint32_t seq, int id, int val, int status, const std::string& msg) {
        std::lock_guard<std::mutex> lock(s_log_mutex);
        StatusLog entry;
        entry.seq = seq;
        entry.feature_id = id;
        entry.value = val;
        entry.status = status;
        entry.message = msg;
        entry.timestamp = (float)(std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count() % 1000000) / 1000.0f;

        s_status_logs.push_back(entry);
        if (s_status_logs.size() > 25) {
            s_status_logs.pop_front();
        }
        s_last_message = msg;
    }

    static bool SendAll(SOCKET s, const void* data, int total) {
        const char* ptr = (const char*)data;
        int remaining = total;
        while (remaining > 0) {
            int sent = send(s, ptr, remaining, 0);
            if (sent == SOCKET_ERROR || sent <= 0) {
                return false;
            }
            remaining -= sent;
            ptr += sent;
        }
        return true;
    }

    static bool RecvExact(SOCKET s, void* data, int total) {
        char* ptr = (char*)data;
        int remaining = total;
        while (remaining > 0) {
            int r = recv(s, ptr, remaining, 0);
            if (r == SOCKET_ERROR || r <= 0) {
                return false;
            }
            remaining -= r;
            ptr += r;
        }
        return true;
    }

    static std::string s_adb_work_dir = "";

    static bool RunProcessSilent(const std::string& cmd_line, int wait_ms = 3500, const char* work_dir = nullptr) {
        STARTUPINFOA si;
        PROCESS_INFORMATION pi;
        memset(&si, 0, sizeof(si));
        memset(&pi, 0, sizeof(pi));
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_HIDE;

        char buf[2048];
        strncpy(buf, cmd_line.c_str(), sizeof(buf) - 1);
        buf[sizeof(buf) - 1] = '\0';

        const char* cwd = work_dir ? work_dir : (s_adb_work_dir.empty() ? nullptr : s_adb_work_dir.c_str());

        if (CreateProcessA(nullptr, buf, nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, cwd, &si, &pi)) {
            // Poll in short slices so Shutdown() can abort a long ADB call.
            int waited = 0;
            while (waited < wait_ms) {
                DWORD r = WaitForSingleObject(pi.hProcess, 100);
                if (r == WAIT_OBJECT_0)
                    break;
                waited += 100;
                if (s_stop_requested.load()) {
                    TerminateProcess(pi.hProcess, 1);
                    break;
                }
            }
            DWORD exit_code = 1;
            GetExitCodeProcess(pi.hProcess, &exit_code);
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);
            return (exit_code == 0);
        }
        return false;
    }

    // Captures stdout+stderr (used to pick the active ADB serial).
    static std::string RunProcessCapture(const std::string& cmd_line, int wait_ms = 2500, const char* work_dir = nullptr) {
        std::string out;

        SECURITY_ATTRIBUTES sa{};
        sa.nLength = sizeof(sa);
        sa.bInheritHandle = TRUE;

        HANDLE rd = nullptr, wr = nullptr;
        if (!CreatePipe(&rd, &wr, &sa, 0))
            return out;
        SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);

        STARTUPINFOA si{};
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
        si.hStdOutput = wr;
        si.hStdError = wr;
        si.wShowWindow = SW_HIDE;

        PROCESS_INFORMATION pi{};
        char buf[2048];
        strncpy(buf, cmd_line.c_str(), sizeof(buf) - 1);
        buf[sizeof(buf) - 1] = '\0';

        const char* cwd = work_dir ? work_dir : (s_adb_work_dir.empty() ? nullptr : s_adb_work_dir.c_str());

        BOOL created = CreateProcessA(nullptr, buf, nullptr, nullptr, TRUE,
                                      CREATE_NO_WINDOW, nullptr, cwd, &si, &pi);
        CloseHandle(wr);
        if (!created) {
            CloseHandle(rd);
            return out;
        }

        char tmp[2048];
        int elapsed = 0;
        for (;;) {
            DWORD avail = 0;
            while (PeekNamedPipe(rd, nullptr, 0, nullptr, &avail, nullptr) && avail > 0) {
                DWORD got = 0;
                if (!ReadFile(rd, tmp, (DWORD)(std::min)((size_t)avail, sizeof(tmp)), &got, nullptr) || got == 0)
                    break;
                out.append(tmp, got);
            }

            if (WaitForSingleObject(pi.hProcess, 40) == WAIT_OBJECT_0)
                break;

            elapsed += 40;
            if (elapsed >= wait_ms || s_stop_requested.load()) {
                TerminateProcess(pi.hProcess, 1);
                break;
            }
        }

        // Final drain of anything buffered at exit.
        for (int i = 0; i < 8; ++i) {
            DWORD avail = 0;
            if (!PeekNamedPipe(rd, nullptr, 0, nullptr, &avail, nullptr) || avail == 0)
                break;
            DWORD got = 0;
            if (!ReadFile(rd, tmp, (DWORD)(std::min)((size_t)avail, sizeof(tmp)), &got, nullptr) || got == 0)
                break;
            out.append(tmp, got);
        }

        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        CloseHandle(rd);
        return out;
    }

    static bool IsEmulatorRunning() {
        static const wchar_t* names[] = {
            L"HD-Player.exe", L"MSIAppPlayer.exe", L"MEmu.exe", L"MEmuConsole.exe", L"MEmuHeadless.exe",
            L"dnplayer.exe", L"Ld9BoxHeadless.exe", L"LdBoxHeadless.exe", L"dnmultiplayer.exe",
            L"BlueStacks.exe", L"Nox.exe", L"NoxVMHandle.exe", L"MuMuPlayer.exe", L"MuMuNxDevice.exe",
            L"nemuplayer.exe", L"ProjectTitan.exe"
        };

        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snap == INVALID_HANDLE_VALUE)
            return false;

        PROCESSENTRY32W entry{};
        entry.dwSize = sizeof(entry);
        bool found = false;
        if (Process32FirstW(snap, &entry)) {
            do {
                for (const wchar_t* name : names) {
                    if (_wcsicmp(entry.szExeFile, name) == 0) {
                        found = true;
                        break;
                    }
                }
                if (found)
                    break;
            } while (Process32NextW(snap, &entry));
        }
        CloseHandle(snap);
        return found;
    }

    static std::string PickSerial(const std::string& devices) {
        std::istringstream ss(devices);
        std::string line;
        std::string first;
        while (std::getline(ss, line)) {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            if (line.empty() || line.find("List of devices") != std::string::npos)
                continue;

            std::istringstream liness(line);
            std::string serial, state;
            if (liness >> serial >> state) {
                if (state == "device") {
                    if (serial.rfind("emulator-", 0) == 0)
                        return serial;
                    if (first.empty())
                        first = serial;
                    if (serial.rfind("127.0.0.1:5555", 0) == 0)
                        first = serial;
                }
            }
        }
        return first;
    }

    // Directory that owns the running EXE. All required libs travel next to
    // the EXE (or in its NEW EXE subfolder) so the tool stays portable.
    static std::string GetModuleDir() {
        char path[MAX_PATH] = {0};
        DWORD len = GetModuleFileNameA(nullptr, path, MAX_PATH);
        if (len == 0 || len >= MAX_PATH)
            return ".";
        std::string dir(path, len);
        const size_t slash = dir.find_last_of("\\/");
        if (slash != std::string::npos)
            dir.resize(slash);
        return dir;
    }

#define RES_ID_LIBINJECT  101
#define RES_ID_LIBCHEAT   102
#define RES_ID_LIBCORE    103
#define RES_ID_ADB        104
#define RES_ID_ADBAPI     105
#define RES_ID_ADBUSB     106

    static std::string GetRuntimeOutputDir() {
        char tempPath[MAX_PATH] = {0};
        if (GetTempPathA(MAX_PATH, tempPath) == 0) {
            return ".";
        }
        std::string runDir = std::string(tempPath) + "KernelSilentAimMax";
        CreateDirectoryA(runDir.c_str(), nullptr);
        return runDir;
    }

    static bool ExtractResourceToFile(int resId, const std::string& targetPath) {
        HRSRC hRes = FindResourceA(nullptr, MAKEINTRESOURCEA(resId), (LPCSTR)RT_RCDATA);
        if (!hRes) return false;
        HGLOBAL hData = LoadResource(nullptr, hRes);
        if (!hData) return false;
        DWORD size = SizeofResource(nullptr, hRes);
        const void* ptr = LockResource(hData);
        if (!ptr || size == 0) return false;

        HANDLE hCheck = CreateFileA(targetPath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (hCheck != INVALID_HANDLE_VALUE) {
            LARGE_INTEGER fsz;
            if (GetFileSizeEx(hCheck, &fsz) && fsz.QuadPart == (LONGLONG)size) {
                CloseHandle(hCheck);
                return true;
            }
            CloseHandle(hCheck);
        }

        HANDLE hFile = CreateFileA(targetPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hFile == INVALID_HANDLE_VALUE) return false;
        DWORD written = 0;
        BOOL ok = WriteFile(hFile, ptr, size, &written, nullptr);
        CloseHandle(hFile);
        return (ok && written == size);
    }

    static void EnsurePayloadExtracted() {
        std::string runDir = GetRuntimeOutputDir();
        ExtractResourceToFile(RES_ID_LIBINJECT, runDir + "\\libinjectEmulator.so");
        ExtractResourceToFile(RES_ID_LIBCHEAT,  runDir + "\\libTERMINALX999Cheats.so");
        ExtractResourceToFile(RES_ID_LIBCORE,   runDir + "\\libamithcore.so");
        ExtractResourceToFile(RES_ID_ADB,       runDir + "\\adb.exe");
        ExtractResourceToFile(RES_ID_ADBAPI,    runDir + "\\AdbWinApi.dll");
        ExtractResourceToFile(RES_ID_ADBUSB,    runDir + "\\AdbWinUsbApi.dll");
    }

    static std::string FindFileOnDisk(const std::string& filename) {
        const std::string exe_dir = GetModuleDir();
        const std::string runDir  = GetRuntimeOutputDir();

        std::vector<std::string> searchPaths;
        searchPaths.push_back(exe_dir + "\\" + filename);
        searchPaths.push_back(exe_dir + "\\NEW EXE\\" + filename);
        searchPaths.push_back(".\\" + filename);
        searchPaths.push_back(".\\NEW EXE\\" + filename);
        searchPaths.push_back("..\\" + filename);
        searchPaths.push_back("..\\NEW EXE\\" + filename);
        searchPaths.push_back(runDir + "\\" + filename);

        for (const auto& path : searchPaths) {
            DWORD attr = GetFileAttributesA(path.c_str());
            if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
                return path;
            }
        }

        // If not found in any local folder, extract from embedded resources
        EnsurePayloadExtracted();
        std::string fallback = runDir + "\\" + filename;
        DWORD attr = GetFileAttributesA(fallback.c_str());
        if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
            return fallback;
        }

        return "";
    }

    static std::string GetProcessDirByPid(DWORD pid) {
        std::string dir = "";
        HANDLE hProcess = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (hProcess) {
            char path[MAX_PATH] = {0};
            DWORD size = MAX_PATH;
            if (QueryFullProcessImageNameA(hProcess, 0, path, &size)) {
                std::string full(path, size);
                size_t slash = full.find_last_of("\\/");
                if (slash != std::string::npos) {
                    dir = full.substr(0, slash);
                }
            }
            CloseHandle(hProcess);
        }
        return dir;
    }

    static std::string ReadRegistryString(HKEY root, const std::string& subkey, const std::string& valueName) {
        HKEY hKey = nullptr;
        if (RegOpenKeyExA(root, subkey.c_str(), 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
            char buf[MAX_PATH] = {0};
            DWORD size = sizeof(buf);
            DWORD type = 0;
            if (RegQueryValueExA(hKey, valueName.c_str(), nullptr, &type, (LPBYTE)buf, &size) == ERROR_SUCCESS) {
                RegCloseKey(hKey);
                return std::string(buf);
            }
            RegCloseKey(hKey);
        }
        return "";
    }

    static std::vector<int> GetBlueStacksAdbPorts() {
        std::vector<int> ports;
        std::vector<std::string> confPaths;
        confPaths.push_back("C:\\ProgramData\\BlueStacks_nxt\\bluestacks.conf");
        confPaths.push_back("C:\\ProgramData\\BlueStacks_msi5\\bluestacks.conf");

        std::string bstkData = ReadRegistryString(HKEY_LOCAL_MACHINE, "SOFTWARE\\BlueStacks_nxt", "DataDir");
        if (!bstkData.empty()) confPaths.push_back(bstkData + "\\bluestacks.conf");
        std::string msiData = ReadRegistryString(HKEY_LOCAL_MACHINE, "SOFTWARE\\BlueStacks_msi5", "DataDir");
        if (!msiData.empty()) confPaths.push_back(msiData + "\\bluestacks.conf");

        for (const auto& conf : confPaths) {
            FILE* fp = nullptr;
            if (fopen_s(&fp, conf.c_str(), "r") == 0 && fp) {
                char line[512];
                while (fgets(line, sizeof(line), fp)) {
                    if (strstr(line, ".status.adb_port=")) {
                        char* eq = strchr(line, '=');
                        if (eq) {
                            eq++;
                            while (*eq == ' ' || *eq == '\"') eq++;
                            int p = atoi(eq);
                            if (p > 1024 && p < 65535) {
                                ports.push_back(p);
                            }
                        }
                    }
                }
                fclose(fp);
            }
        }
        return ports;
    }

    static std::string FindAdbExecutable() {
        std::vector<std::string> candidates;
        const std::string exe_dir = GetModuleDir();
        const std::string runDir  = GetRuntimeOutputDir();

        // 1. Files in current EXE folder or subfolders
        candidates.push_back(exe_dir + "\\HD-Adb.exe");
        candidates.push_back(exe_dir + "\\adb.exe");
        candidates.push_back(exe_dir + "\\NEW EXE\\HD-Adb.exe");
        candidates.push_back(exe_dir + "\\NEW EXE\\adb.exe");
        candidates.push_back(".\\HD-Adb.exe");
        candidates.push_back(".\\adb.exe");
        candidates.push_back(".\\NEW EXE\\HD-Adb.exe");
        candidates.push_back(".\\NEW EXE\\adb.exe");
        candidates.push_back(runDir + "\\adb.exe");

        // 2. Running emulator processes - discover exact install directory!
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snap != INVALID_HANDLE_VALUE) {
            PROCESSENTRY32W pe{};
            pe.dwSize = sizeof(pe);
            if (Process32FirstW(snap, &pe)) {
                do {
                    if (_wcsicmp(pe.szExeFile, L"HD-Player.exe") == 0 ||
                        _wcsicmp(pe.szExeFile, L"MSIAppPlayer.exe") == 0 ||
                        _wcsicmp(pe.szExeFile, L"BlueStacks.exe") == 0) {
                        std::string pdir = GetProcessDirByPid(pe.th32ProcessID);
                        if (!pdir.empty()) {
                            candidates.push_back(pdir + "\\HD-Adb.exe");
                            candidates.push_back(pdir + "\\adb.exe");
                        }
                    } else if (_wcsicmp(pe.szExeFile, L"dnplayer.exe") == 0 ||
                               _wcsicmp(pe.szExeFile, L"Ld9BoxHeadless.exe") == 0 ||
                               _wcsicmp(pe.szExeFile, L"LdBoxHeadless.exe") == 0) {
                        std::string pdir = GetProcessDirByPid(pe.th32ProcessID);
                        if (!pdir.empty()) {
                            candidates.push_back(pdir + "\\adb.exe");
                        }
                    } else if (_wcsicmp(pe.szExeFile, L"MEmu.exe") == 0 ||
                               _wcsicmp(pe.szExeFile, L"MEmuConsole.exe") == 0) {
                        std::string pdir = GetProcessDirByPid(pe.th32ProcessID);
                        if (!pdir.empty()) {
                            candidates.push_back(pdir + "\\adb.exe");
                        }
                    } else if (_wcsicmp(pe.szExeFile, L"Nox.exe") == 0 ||
                               _wcsicmp(pe.szExeFile, L"NoxVMHandle.exe") == 0) {
                        std::string pdir = GetProcessDirByPid(pe.th32ProcessID);
                        if (!pdir.empty()) {
                            candidates.push_back(pdir + "\\nox_adb.exe");
                            candidates.push_back(pdir + "\\adb.exe");
                        }
                    } else if (_wcsicmp(pe.szExeFile, L"MuMuPlayer.exe") == 0 ||
                               _wcsicmp(pe.szExeFile, L"MuMuNxDevice.exe") == 0) {
                        std::string pdir = GetProcessDirByPid(pe.th32ProcessID);
                        if (!pdir.empty()) {
                            candidates.push_back(pdir + "\\adb.exe");
                            candidates.push_back(pdir + "\\..\\shell\\adb.exe");
                        }
                    }
                } while (Process32NextW(snap, &pe));
            }
            CloseHandle(snap);
        }

        // 3. Registry paths for emulators
        std::string bstkDir = ReadRegistryString(HKEY_LOCAL_MACHINE, "SOFTWARE\\BlueStacks_nxt", "InstallDir");
        if (!bstkDir.empty()) {
            candidates.push_back(bstkDir + "HD-Adb.exe");
            candidates.push_back(bstkDir + "\\HD-Adb.exe");
        }
        std::string msiDir = ReadRegistryString(HKEY_LOCAL_MACHINE, "SOFTWARE\\BlueStacks_msi5", "InstallDir");
        if (!msiDir.empty()) {
            candidates.push_back(msiDir + "HD-Adb.exe");
            candidates.push_back(msiDir + "\\HD-Adb.exe");
        }
        std::string ldDir = ReadRegistryString(HKEY_CURRENT_USER, "Software\\leidian\\LDPlayer9", "InstallDir");
        if (!ldDir.empty()) candidates.push_back(ldDir + "\\adb.exe");
        std::string ldDir2 = ReadRegistryString(HKEY_LOCAL_MACHINE, "SOFTWARE\\XuanZhi\\LDPlayer9", "InstallDir");
        if (!ldDir2.empty()) candidates.push_back(ldDir2 + "\\adb.exe");
        std::string memuDir = ReadRegistryString(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microvirt\\MEmu", "InstallDir");
        if (!memuDir.empty()) candidates.push_back(memuDir + "\\adb.exe");

        // 4. Drive scan for common installation paths (C:, D:, E:, F:)
        const char drives[] = {'C', 'D', 'E', 'F'};
        for (char d : drives) {
            std::string drv = std::string(1, d) + ":";
            candidates.push_back(drv + "\\Program Files\\BlueStacks_nxt\\HD-Adb.exe");
            candidates.push_back(drv + "\\Program Files\\BlueStacks_msi5\\HD-Adb.exe");
            candidates.push_back(drv + "\\Program Files (x86)\\BlueStacks_nxt\\HD-Adb.exe");
            candidates.push_back(drv + "\\Program Files (x86)\\BlueStacks_msi5\\HD-Adb.exe");
            candidates.push_back(drv + "\\BlueStacks_nxt\\HD-Adb.exe");
            candidates.push_back(drv + "\\LDPlayer\\LDPlayer9\\adb.exe");
            candidates.push_back(drv + "\\LDPlayer9\\adb.exe");
            candidates.push_back(drv + "\\leidian\\LDPlayer9\\adb.exe");
            candidates.push_back(drv + "\\Program Files\\Microvirt\\MEmu\\adb.exe");
            candidates.push_back(drv + "\\Microvirt\\MEmu\\adb.exe");
            candidates.push_back(drv + "\\Program Files\\Nox\\bin\\nox_adb.exe");
            candidates.push_back(drv + "\\Program Files\\Nox\\bin\\adb.exe");
            candidates.push_back(drv + "\\Nox\\bin\\adb.exe");
        }

        // 5. Android SDK platform-tools
        char local_app_data[MAX_PATH] = {0};
        if (GetEnvironmentVariableA("LOCALAPPDATA", local_app_data, MAX_PATH) > 0) {
            candidates.push_back(std::string(local_app_data) + "\\Android\\Sdk\\platform-tools\\adb.exe");
        }

        for (const auto& path : candidates) {
            DWORD attr = GetFileAttributesA(path.c_str());
            if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
                size_t slash = path.find_last_of("\\/");
                if (slash != std::string::npos) {
                    s_adb_work_dir = path.substr(0, slash);
                }
                return path;
            }
        }

        // 6. Fallback: extract embedded ADB into runtime directory
        EnsurePayloadExtracted();
        std::string embeddedAdb = runDir + "\\adb.exe";
        DWORD attr = GetFileAttributesA(embeddedAdb.c_str());
        if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
            s_adb_work_dir = runDir;
            return embeddedAdb;
        }

        return "adb.exe";
    }

    // ADB Inject + APK helper install + port forward
    // Flow: ADB connect → install amithnew.apk helper (if needed) →
    //       push+inject libTERMINALX999Cheats.so → forward ports 28888/13337
    bool RunAdbDirectInject(int port) {
        std::string adb = FindAdbExecutable();

        // 1. Locate native libs
        std::string libInj   = FindFileOnDisk("libinjectEmulator.so");
        if (libInj.empty()) libInj = FindFileOnDisk("libinject");
        std::string libCheat = FindFileOnDisk("libTERMINALX999Cheats.so");
        std::string apkPath  = FindFileOnDisk("amithnew.apk");

        bool hasLibs = !libInj.empty() && !libCheat.empty();
        bool hasApk  = !apkPath.empty();

        if (!hasLibs && !hasApk) {
            AddLog(0, 0, 0, 1, "[ADB] MISSING: libinjectEmulator.so + libTERMINALX999Cheats.so + amithnew.apk not found next to exe");
            return false;
        }

        // 2. Start ADB server
        RunProcessSilent("\"" + adb + "\" start-server", 2500);

        // 3. Connect all known emulator ADB ports
        std::vector<int> bstkPorts = GetBlueStacksAdbPorts();
        for (int p : bstkPorts)
            RunProcessSilent("\"" + adb + "\" connect 127.0.0.1:" + std::to_string(p), 800);

        const int emulatorPorts[] = {5555, 5554, 5556, 5558, 5565, 16384, 7555, 21503, 62001};
        for (int p : emulatorPorts)
            RunProcessSilent("\"" + adb + "\" connect 127.0.0.1:" + std::to_string(p), 600);

        // 4. Pick connected device serial
        std::string devices = RunProcessCapture("\"" + adb + "\" devices", 2500);
        std::string serial  = PickSerial(devices);
        if (serial.empty()) {
            AddLog(0, 0, 0, 1,
                IsEmulatorRunning()
                    ? "[ADB] Emulator found but ADB not connected - enable ADB in emulator settings"
                    : "[ADB] No emulator running - open BlueStacks / LDPlayer first");
            return false;
        }
        AddLog(0, 0, 0, 0, "[ADB] Device: " + serial);

        const std::string S = " -s " + serial + " ";

        // 5. Install amithnew.apk helper service (opens port 13337 as a service)
        //    Only install if not already present to save time.
        if (hasApk) {
            std::string pkgCheck = RunProcessCapture(
                "\"" + adb + "\"" + S + "shell pm list packages com.amith.newapp", 1500);
            bool alreadyInstalled = pkgCheck.find("com.amith.newapp") != std::string::npos;
            if (!alreadyInstalled) {
                AddLog(0, 0, 0, 0, "[ADB] Installing amithnew helper APK...");
                RunProcessSilent("\"" + adb + "\"" + S + "install -r -d \"" + apkPath + "\"", 12000);
            } else {
                AddLog(0, 0, 0, 0, "[ADB] amithnew helper already installed");
            }
            // Start the helper service (it opens port 13337)
            RunProcessSilent("\"" + adb + "\"" + S +
                "shell am start -n com.amith.newapp/.MainActivity 2>/dev/null", 2000);
            RunProcessSilent("\"" + adb + "\"" + S +
                "shell am startservice com.amith.newapp/.BackendService 2>/dev/null", 2000);
        }

        if (s_stop_requested.load()) return false;

        // 6. Push + inject libTERMINALX999Cheats.so into game process (stealth, no-APK path)
        if (hasLibs) {
            // Wipe old artifacts
            RunProcessSilent("\"" + adb + "\"" + S +
                "shell \"rm -f /data/local/tmp/libmeuovo.so /data/local/tmp/sys_helper 2>/dev/null\"", 1200);

            const std::string stealthLib = "/data/local/tmp/libmeuovo.so";
            const std::string stealthInj = "/data/local/tmp/sys_helper";

            bool pushOk = true;
            pushOk &= RunProcessSilent("\"" + adb + "\"" + S +
                "push \"" + libInj + "\" " + stealthInj, 5000);
            pushOk &= RunProcessSilent("\"" + adb + "\"" + S +
                "push \"" + libCheat + "\" " + stealthLib, 6000);

            if (!pushOk) {
                AddLog(0, 0, 0, 1, "[ADB] Push failed - check ADB write permissions");
            } else {
                // chmod via bstk su (BlueStacks root), regular su, then plain
                const std::string chmod_cmd = "chmod 777 " + stealthInj + " " + stealthLib + " 2>/dev/null";
                RunProcessSilent("\"" + adb + "\"" + S + "shell \"/system/xbin/bstk/su -c '" + chmod_cmd + "'\"", 1500);
                RunProcessSilent("\"" + adb + "\"" + S + "shell \"su -c '" + chmod_cmd + "'\"", 1500);
                RunProcessSilent("\"" + adb + "\"" + S + "shell \"" + chmod_cmd + "\"", 1200);

                RunProcessSilent("\"" + adb + "\"" + S + "shell \"setenforce 1 2>/dev/null\"", 600);

                if (s_stop_requested.load()) return false;

                // Detect which FF package is running
                std::string pidMax = RunProcessCapture("\"" + adb + "\"" + S + "shell pidof com.dts.freefiremax", 1200);
                std::string pidTh  = RunProcessCapture("\"" + adb + "\"" + S + "shell pidof com.dts.freefireth", 1200);
                bool maxOn = !pidMax.empty() && pidMax.find_first_of("0123456789") != std::string::npos;
                bool thOn  = !pidTh.empty()  && pidTh.find_first_of("0123456789")  != std::string::npos;

                auto doInject = [&](const std::string& pkg) {
                    std::string injCmd = stealthInj + " -pkg " + pkg + " -lib " + stealthLib + " -open -dl_memfd";
                    RunProcessSilent("\"" + adb + "\"" + S + "shell \"/system/xbin/bstk/su -c '" + injCmd + "' 2>/dev/null\"", 4000);
                    RunProcessSilent("\"" + adb + "\"" + S + "shell \"su -c '" + injCmd + "' 2>/dev/null\"", 4000);
                    RunProcessSilent("\"" + adb + "\"" + S + "shell \"" + injCmd + " 2>/dev/null\"", 3500);
                };

                if (maxOn) {
                    AddLog(0, 0, 0, 0, "[ADB] Injecting into Free Fire MAX (PID found)...");
                    doInject("com.dts.freefiremax");
                } else if (thOn) {
                    AddLog(0, 0, 0, 0, "[ADB] Injecting into Free Fire Normal (PID found)...");
                    doInject("com.dts.freefireth");
                } else {
                    AddLog(0, 0, 0, 1, "[ADB] WARNING: Game process not found - open FF in emulator first!");
                    // Still try inject anyway (game may not be in foreground but running)
                    doInject("com.dts.freefiremax");
                    doInject("com.dts.freefireth");
                }

                // Wipe disk traces immediately after injection
                RunProcessSilent("\"" + adb + "\"" + S +
                    "shell \"rm -f " + stealthInj + " " + stealthLib + " 2>/dev/null\"", 1200);
                RunProcessSilent("\"" + adb + "\"" + S + "shell \"logcat -c 2>/dev/null\"", 800);
            }
        }

        if (s_stop_requested.load()) return false;

        // 7. Forward TCP ports: 28888 (DirectLib) + 13337 (KCTP / helper APK)
        RunProcessSilent("\"" + adb + "\"" + S + "forward tcp:28888 tcp:28888", 2000);
        RunProcessSilent("\"" + adb + "\"" + S + "forward tcp:13337 tcp:13337", 2000);
        RunProcessSilent("\"" + adb + "\"" + S + "forward tcp:13337 localabstract:FHKFKLFLF", 2000);
        if (port > 0 && port != 5555 && port != 13337 && port != 28888)
            RunProcessSilent("\"" + adb + "\"" + S + "forward tcp:" + std::to_string(port) + " tcp:" + std::to_string(port), 1200);

        AddLog(0, 0, 0, 0, "[ADB] Done - ports 28888 / 13337 forwarded. Click CONNECT.");
        return true;
    }

    bool RunAdbForward(int port) {
        return RunAdbDirectInject(port);
    }

    // Direct Lib Transaction helper
    // Wire: [4-byte big-endian len = 25][25 bytes RequestWire packed]
    // Response: [4-byte big-endian len][payload bytes] — first byte = success flag
    static bool TransmitDirectRequest(SOCKET s, const DirectLibRequest& req, DirectLibResponse* outResp = nullptr) {
        uint32_t wire_len = htonl(sizeof(DirectLibRequest)); // always 25
        if (!SendAll(s, &wire_len, sizeof(uint32_t))) { s_link_ok.store(false); return false; }
        if (!SendAll(s, &req, sizeof(DirectLibRequest))) { s_link_ok.store(false); return false; }

        uint32_t resp_len_hdr = 0;
        if (!RecvExact(s, &resp_len_hdr, sizeof(uint32_t))) { s_link_ok.store(false); return false; }
        uint32_t resp_len = ntohl(resp_len_hdr);
        // Accept up to 65536 bytes (working client WireResponseBytes = 9665)
        if (resp_len == 0 || resp_len > 65536) { s_link_ok.store(false); return false; }

        std::vector<char> buf(resp_len);
        if (!RecvExact(s, buf.data(), (int)resp_len)) { s_link_ok.store(false); return false; }

        bool success = (buf[0] != 0); // first byte = success/connected flag
        if (outResp && resp_len >= sizeof(bool) + sizeof(int32_t)) {
            memcpy(outResp, buf.data(), (std::min)(sizeof(DirectLibResponse), (size_t)resp_len));
        }
        // Treat any valid response as success (library may return false for init but still be live)
        return true;
    }

    // Mapping from frontend feature IDs to DirectLibRequest Mode and payload
    static void DispatchDirectFeature(SOCKET s, int feature_id, int value, float float_val) {
        DirectLibRequest req;
        memset(&req, 0, sizeof(req));

        switch (feature_id) {
            // General & Aimbot
            case 102: // Enable Functions
                req.Mode = 3;
                req.boolean = (value == 1);
                TransmitDirectRequest(s, req);
                AddLog(0, feature_id, value, 0, value ? "Enable Functions: ON" : "Enable Functions: OFF");
                break;

            case 104: // FOV
                req.Mode = 104;
                req.value = value;
                TransmitDirectRequest(s, req);
                AddLog(0, feature_id, value, 0, "Aimbot FOV updated");
                break;

            case 1063: // Aimkill Send
                req.Mode = 1063;
                req.boolean = (value == 1);
                TransmitDirectRequest(s, req);
                {
                    DirectLibRequest fovReq;
                    memset(&fovReq, 0, sizeof(fovReq));
                    fovReq.Mode = 104;
                    fovReq.value = (value == 1 ? 120 : 0);
                    TransmitDirectRequest(s, fovReq);
                }
                AddLog(0, feature_id, value, 0, value ? "Aimkill Send: ON (FOV 120 Safe)" : "Aimkill Send: OFF");
                break;

            case 59926: // Target 360
                req.Mode = 59926;
                req.boolean = (value == 1);
                TransmitDirectRequest(s, req);
                AddLog(0, feature_id, value, 0, value ? "Target 360*: ON" : "Target 360*: OFF");
                break;

            case 5658: // Downkill Normal
                req.Mode = 504;
                req.boolean = (value == 1);
                TransmitDirectRequest(s, req);
                AddLog(0, feature_id, value, 0, value ? "Downkill Normal: ON" : "Downkill Normal: OFF");
                break;

            case 1058: // Safe Aimkill
            case 110:
                req.Mode = 1049;
                req.boolean = (value == 1);
                TransmitDirectRequest(s, req);
                {
                    DirectLibRequest fovReq;
                    memset(&fovReq, 0, sizeof(fovReq));
                    fovReq.Mode = 104;
                    fovReq.value = (value == 1 ? 90 : 0);
                    TransmitDirectRequest(s, fovReq);
                }
                AddLog(0, feature_id, value, 0, value ? "Safe Aimkill: ON (FOV 90 Safe)" : "Safe Aimkill: OFF");
                break;

            case 991925: // Aimkill Take
                req.Mode = 991925;
                req.boolean = (value == 1);
                TransmitDirectRequest(s, req);
                {
                    DirectLibRequest sendReq;
                    memset(&sendReq, 0, sizeof(sendReq));
                    sendReq.Mode = 1044;
                    sendReq.boolean = (value == 1);
                    TransmitDirectRequest(s, sendReq);
                }
                AddLog(0, feature_id, value, 0, value ? "Aimkill Take: ON" : "Aimkill Take: OFF");
                break;

            case 111: // Rise Up
                req.Mode = 5657;
                req.boolean = (value == 1);
                TransmitDirectRequest(s, req);
                AddLog(0, feature_id, value, 0, value ? "Rise Up: ON" : "Rise Up: OFF");
                break;

            case 5660: // Flyhack Height
                req.Mode = 5660;
                req.value = value;
                TransmitDirectRequest(s, req);
                AddLog(0, feature_id, value, 0, "Flyhack Height updated");
                break;

            case 59910: // Auto Telespot
                req.Mode = 59910;
                req.boolean = (value == 1);
                TransmitDirectRequest(s, req);
                AddLog(0, feature_id, value, 0, value ? "Auto Telespot: ON" : "Auto Telespot: OFF");
                break;

            case 523: // Target Lock
                req.Mode = 523;
                req.boolean = (value == 1);
                TransmitDirectRequest(s, req);
                AddLog(0, feature_id, value, 0, value ? "Target Lock: ON" : "Target Lock: OFF");
                break;

            case 508: // Auto Switch Safe
                req.Mode = 508;
                req.boolean = (value == 1);
                TransmitDirectRequest(s, req);
                AddLog(0, feature_id, value, 0, value ? "Auto Switch Safe: ON" : "Auto Switch Safe: OFF");
                break;

            case 517: // Speed Timer
                req.Mode = 517;
                req.boolean = (value == 1);
                TransmitDirectRequest(s, req);
                AddLog(0, feature_id, value, 0, value ? "Speed Timer: ON" : "Speed Timer: OFF");
                break;

            case 1057: // Up Player
                req.Mode = 1052;
                req.boolean = (value == 1);
                TransmitDirectRequest(s, req);
                if (value == 1) {
                    DirectLibRequest liftReq;
                    memset(&liftReq, 0, sizeof(liftReq));
                    liftReq.Mode = 1059;
                    liftReq.value = (int)(float_val > 0.0f ? float_val * 10.0f : 15);
                    TransmitDirectRequest(s, liftReq);
                }
                AddLog(0, feature_id, value, 0, value ? "Up Player: ON" : "Up Player: OFF");
                break;

            case 1059: // Up Player Height
                req.Mode = 1059;
                req.value = value;
                TransmitDirectRequest(s, req);
                AddLog(0, feature_id, value, 0, "Up Player Height updated");
                break;

            case 889: // No Bullet Tracking
                req.Mode = 889;
                req.boolean = (value == 1);
                TransmitDirectRequest(s, req);
                AddLog(0, feature_id, value, 0, value ? "No Bullet Tracking: ON" : "No Bullet Tracking: OFF");
                break;

            case 1305: // Back Fake Fix
                req.Mode = 1305;
                req.boolean = (value == 1);
                TransmitDirectRequest(s, req);
                AddLog(0, feature_id, value, 0, value ? "Back Fake Fix: ON" : "Back Fake Fix: OFF");
                break;

            // Memory / Exploits
            case 5666: // Down Cover
                req.Mode = 5666;
                req.boolean = (value == 1);
                TransmitDirectRequest(s, req);
                AddLog(0, feature_id, value, 0, value ? "Down Cover: ON" : "Down Cover: OFF");
                break;

            case 88480: // Fly 80x Simple
                req.Mode = 88480;
                req.boolean = (value == 1);
                TransmitDirectRequest(s, req);
                AddLog(0, feature_id, value, 0, value ? "Fly 80x Simple: ON" : "Fly 80x Simple: OFF");
                break;

            case 7001: // Black Sky
                req.Mode = 7001;
                req.boolean = (value == 1);
                TransmitDirectRequest(s, req);
                AddLog(0, feature_id, value, 0, value ? "Black Sky: ON" : "Black Sky: OFF");
                break;

            case 5661: // Chrono Defender
                req.Mode = 5661;
                req.boolean = (value == 1);
                TransmitDirectRequest(s, req);
                AddLog(0, feature_id, value, 0, value ? "Chrono Defender: ON" : "Chrono Defender: OFF");
                break;

            case 5662: // Football Invisible
                req.Mode = 5662;
                req.boolean = (value == 1);
                TransmitDirectRequest(s, req);
                AddLog(0, feature_id, value, 0, value ? "Football Invisible: ON" : "Football Invisible: OFF");
                break;

            case 5663: // Cancel Invisible
                req.Mode = 5663;
                req.boolean = (value == 1);
                TransmitDirectRequest(s, req);
                AddLog(0, feature_id, value, 0, value ? "Cancel Invisible: ON" : "Cancel Invisible: OFF");
                break;

            case 5677: // Grenade Crasher
                req.Mode = 5677;
                req.boolean = (value == 1);
                TransmitDirectRequest(s, req);
                AddLog(0, feature_id, value, 0, value ? "Grenade Crasher: ON" : "Grenade Crasher: OFF");
                break;

            case 5678: // Grenade Splinters
                req.Mode = 5678;
                req.value = value;
                TransmitDirectRequest(s, req);
                AddLog(0, feature_id, value, 0, "Grenade Splinters updated");
                break;

            case 5020: // Bypass India 400
                req.Mode = 5020;
                req.boolean = (value == 1);
                TransmitDirectRequest(s, req);
                AddLog(0, feature_id, value, 0, value ? "Bypass India 400: ON" : "Bypass India 400: OFF");
                break;

            case 7100: // Look Changer Master
                req.Mode = 7100;
                req.boolean = (value == 1);
                TransmitDirectRequest(s, req);
                AddLog(0, feature_id, value, 0, value ? "Look Changer: ON" : "Look Changer: OFF");
                break;

            case 7101: // Look Changer Others
                req.Mode = 7101;
                req.boolean = (value == 1);
                TransmitDirectRequest(s, req);
                AddLog(0, feature_id, value, 0, value ? "Look Changer Others: ON" : "Look Changer Others: OFF");
                break;

            default:
                if (feature_id >= 7102 && feature_id <= 7131) {
                    req.Mode = feature_id;
                    req.boolean = (value == 1);
                    TransmitDirectRequest(s, req);
                    AddLog(0, feature_id, value, 0, "Look Changer preset applied");
                } else {
                    // Generic fallback
                    req.Mode = feature_id;
                    req.boolean = (value == 1);
                    req.value = value;
                    TransmitDirectRequest(s, req);
                    AddLog(0, feature_id, value, 0, "Command dispatched");
                }
                break;
        }
    }

    static bool ConnectSocket(const std::string& host, int port, int timeout_ms, SOCKET& out) {
        SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (sock == INVALID_SOCKET)
            return false;

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons((u_short)port);
        if (inet_pton(AF_INET, host.c_str(), &addr.sin_addr) != 1) {
            closesocket(sock);
            return false;
        }

        u_long non_blocking = 1;
        ioctlsocket(sock, FIONBIO, &non_blocking);

        int rc = connect(sock, (sockaddr*)&addr, sizeof(addr));
        if (rc == SOCKET_ERROR) {
            const int err = WSAGetLastError();
            if (err != WSAEWOULDBLOCK && err != WSAEINPROGRESS && err != WSAEINVAL) {
                closesocket(sock);
                return false;
            }

            fd_set write_fds;
            FD_ZERO(&write_fds);
            FD_SET(sock, &write_fds);

            timeval tv;
            tv.tv_sec = timeout_ms / 1000;
            tv.tv_usec = (timeout_ms % 1000) * 1000;

            const int sel = select(0, nullptr, &write_fds, nullptr, &tv);
            if (sel <= 0 || !FD_ISSET(sock, &write_fds)) {
                closesocket(sock);
                return false;
            }

            int so_err = 0;
            int err_len = sizeof(so_err);
            getsockopt(sock, SOL_SOCKET, SO_ERROR, (char*)&so_err, &err_len);
            if (so_err != 0) {
                closesocket(sock);
                return false;
            }
        }

        non_blocking = 0;
        ioctlsocket(sock, FIONBIO, &non_blocking);

        DWORD to = (DWORD)timeout_ms;
        setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char*)&to, sizeof(to));
        setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, (const char*)&to, sizeof(to));

        BOOL nodelay = TRUE;
        setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, (const char*)&nodelay, sizeof(nodelay));

        out = sock;
        return true;
    }

    static void ConfigureKeepAlive(SOCKET s) {
        BOOL on = TRUE;
        setsockopt(s, SOL_SOCKET, SO_KEEPALIVE, (const char*)&on, sizeof(on));

        tcp_keepalive ka{};
        ka.onoff = 1;
        ka.keepalivetime = 5000;   // start probing after 5 s idle
        ka.keepaliveinterval = 1000;
        DWORD bytes = 0;
        WSAIoctl(s, SIO_KEEPALIVE_VALS, &ka, sizeof(ka), nullptr, 0, &bytes, nullptr, nullptr);
    }

    // Fresh socket per protocol: a wrong first packet can make the other
    // server drop the connection, so each probe owns its own socket.
    static bool TryDirectLib(const std::string& host, int port, SOCKET& outSock) {
        SOCKET sock = INVALID_SOCKET;
        if (!ConnectSocket(host, port, 900, sock))
            return false;

        // The lib may take a moment to answer the init request.
        DWORD handshake_timeout_ms = 2600;
        setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char*)&handshake_timeout_ms, sizeof(handshake_timeout_ms));
        setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, (const char*)&handshake_timeout_ms, sizeof(handshake_timeout_ms));

        // Wire: [4-byte big-endian len = 25][25-byte DirectLibRequest]
        // Response: [4-byte big-endian len][payload, byte[0] = success]
        DirectLibRequest initReq;
        memset(&initReq, 0, sizeof(initReq));
        initReq.Mode = 1; // InitMode - same handshake the working C# client uses
        initReq.boolean = true;

        uint32_t wire_len = htonl(sizeof(DirectLibRequest));
        bool valid = SendAll(sock, &wire_len, sizeof(uint32_t)) &&
                     SendAll(sock, &initReq, sizeof(DirectLibRequest));

        if (valid) {
            uint32_t resp_len_hdr = 0;
            valid = RecvExact(sock, &resp_len_hdr, sizeof(uint32_t));
            uint32_t resp_len = valid ? ntohl(resp_len_hdr) : 0;
            if (valid && resp_len > 0 && resp_len <= 65536) {
                std::vector<char> buf(resp_len);
                valid = RecvExact(sock, buf.data(), (int)resp_len);
            } else {
                valid = false;
            }
        }

        if (!valid) {
            closesocket(sock);
            return false;
        }

        outSock = sock;
        return true;
    }

    static bool TryKctp(const std::string& host, int port, SOCKET& outSock) {
        SOCKET sock = INVALID_SOCKET;
        if (!ConnectSocket(host, port, 900, sock))
            return false;

        DWORD handshake_timeout_ms = 1200;
        setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char*)&handshake_timeout_ms, sizeof(handshake_timeout_ms));
        setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, (const char*)&handshake_timeout_ms, sizeof(handshake_timeout_ms));

        KctpHeader ping{};
        ping.magic = KCTP_MAGIC;
        ping.seq = 1;
        ping.cmd = KCTP_CMD_PING;
        ping.payload_size = 0;

        bool valid = SendAll(sock, &ping, sizeof(ping));

        KctpHeader pong{};
        if (valid)
            valid = RecvExact(sock, &pong, sizeof(pong)) && pong.magic == KCTP_MAGIC &&
                    pong.payload_size <= 4096;

        if (valid && pong.payload_size > 0) {
            std::vector<char> drain(pong.payload_size);
            valid = RecvExact(sock, drain.data(), (int)drain.size());
        }

        if (!valid) {
            closesocket(sock);
            return false;
        }

        outSock = sock;
        return true;
    }

    static void WorkerThreadLoop() {
        while (!s_stop_requested.load()) {
            if (s_state.load() != State::Connecting) {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                continue;
            }

            std::string target_host;
            int target_port;
            {
                std::lock_guard<std::mutex> lock(s_conn_mutex);
                target_host = s_target_ip;
                target_port = s_port;
            }

            // Target port prioritized first, followed by default 28888 & 13337
            std::vector<int> ports_to_try;
            if (target_port > 0)
                ports_to_try.push_back(target_port);
            if (std::find(ports_to_try.begin(), ports_to_try.end(), 28888) == ports_to_try.end())
                ports_to_try.push_back(28888);
            if (std::find(ports_to_try.begin(), ports_to_try.end(), 13337) == ports_to_try.end())
                ports_to_try.push_back(13337);

            SOCKET connected_sock = INVALID_SOCKET;
            BackendProtocol proto = BackendProtocol::Unknown;
            int chosen_port = 0;

            auto probe_all = [&]() -> bool {
                for (int p : ports_to_try) {
                    if (s_stop_requested.load() || s_state.load() != State::Connecting)
                        return false;

                    // Protocol order matters per port: send KCTP first only on
                    // the KCTP server, DirectLib first everywhere else.
                    if (p == 13337) {
                        if (TryKctp(target_host, p, connected_sock)) {
                            proto = BackendProtocol::KctpBridge;
                            chosen_port = p;
                            return true;
                        }
                        if (TryDirectLib(target_host, p, connected_sock)) {
                            proto = BackendProtocol::DirectLib;
                            chosen_port = p;
                            return true;
                        }
                    } else {
                        if (TryDirectLib(target_host, p, connected_sock)) {
                            proto = BackendProtocol::DirectLib;
                            chosen_port = p;
                            return true;
                        }
                        if (TryKctp(target_host, p, connected_sock)) {
                            proto = BackendProtocol::KctpBridge;
                            chosen_port = p;
                            return true;
                        }
                    }
                }
                return false;
            };

            bool connected_ok = probe_all();

            // On explicit user Connect: run ADB inject once per session (no 60s gate).
            // s_inject_done prevents repeated inject on every retry cycle.
            if (!connected_ok && s_inject_requested.exchange(false) && !s_inject_done.load()) {
                s_inject_done.store(true);
                s_last_inject_ms = GetTickCount64();
                AddLog(0, 0, 0, 0, "Injecting direct lib (no APK)...");
                RunAdbDirectInject(target_port);
                if (!s_stop_requested.load() && s_state.load() == State::Connecting) {
                    // Give ADB forward a moment to register on localhost
                    std::this_thread::sleep_for(std::chrono::milliseconds(800));
                    connected_ok = probe_all();
                }
            }

            if (!connected_ok || connected_sock == INVALID_SOCKET) {
                int attempt = s_connect_attempt.fetch_add(1) + 1;
                // After 5 retries (~10 s total) give up and show actionable error.
                const int MAX_ATTEMPTS = 5;
                if (!s_auto_reconnect.load() || attempt >= MAX_ATTEMPTS) {
                    s_state.store(State::Error);
                    s_connect_attempt.store(0);
                    AddLog(0, 0, 0, 1,
                        attempt >= MAX_ATTEMPTS
                            ? "FAILED: Game lib not found on port 28888/13337. Open game first, then INJECT, then CONNECT."
                            : "Connection failed: game lib not responding.");
                } else {
                    const ULONGLONG now = GetTickCount64();
                    if (now - s_last_wait_log_ms >= 3000) {
                        s_last_wait_log_ms = now;
                        char buf[128];
                        snprintf(buf, sizeof(buf),
                            "Probing port 28888/13337... (%d/%d)", attempt, MAX_ATTEMPTS);
                        AddLog(0, 0, 0, 1, buf);
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(1500));
                }
                continue;
            }

            // User pressed Disconnect while the probe was running.
            if (s_state.load() != State::Connecting) {
                closesocket(connected_sock);
                connected_sock = INVALID_SOCKET;
                continue;
            }

            {
                std::lock_guard<std::mutex> lock(s_socket_mutex);
                // A Disconnect() may have landed while the socket probe was
                // still running. Re-check under the socket lock so the user's
                // request always wins and we never publish a dead link.
                if (s_state.load() != State::Connecting || s_stop_requested.load()) {
                    closesocket(connected_sock);
                    connected_sock = INVALID_SOCKET;
                    continue;
                }
                s_socket = connected_sock;
                s_active_port.store(chosen_port);
                s_protocol.store(proto);
                s_state.store(State::Connected);
                s_link_ok.store(true);
                s_inject_requested.store(false);
                s_last_wait_log_ms = 0;
            }

            DWORD session_timeout_ms = 4000;
            setsockopt(connected_sock, SOL_SOCKET, SO_RCVTIMEO, (const char*)&session_timeout_ms, sizeof(session_timeout_ms));
            setsockopt(connected_sock, SOL_SOCKET, SO_SNDTIMEO, (const char*)&session_timeout_ms, sizeof(session_timeout_ms));
            ConfigureKeepAlive(connected_sock);

            if (proto == BackendProtocol::DirectLib) {
                AddLog(0, 0, 0, 0, "CONNECTED DIRECTLY to game lib [Port: " + std::to_string(chosen_port) + "] (NO APK)");
                // Auto-enable Bypass India 400 (Mode 5020) for anti-ban protection
                DirectLibRequest bypassReq;
                memset(&bypassReq, 0, sizeof(bypassReq));
                bypassReq.Mode = 5020;
                bypassReq.boolean = true;
                TransmitDirectRequest(connected_sock, bypassReq);
                AddLog(0, 5020, 1, 0, "[Anti-Ban] Bypass India 400 Activated");
            } else {
                AddLog(0, 0, 0, 0, "Connected to KCTP bridge (" + target_host + ":" + std::to_string(chosen_port) + ")");
            }

            auto last_heartbeat = std::chrono::steady_clock::now();

            while (!s_stop_requested.load() && s_state.load() == State::Connected) {
                OutboundCommand cmd;
                bool has_cmd = false;
                {
                    std::lock_guard<std::mutex> q_lock(s_queue_mutex);
                    if (!s_outbound_queue.empty()) {
                        cmd = s_outbound_queue.front();
                        s_outbound_queue.pop();
                        has_cmd = true;
                    }
                }

                if (has_cmd) {
                    auto t0 = std::chrono::steady_clock::now();

                    if (proto == BackendProtocol::DirectLib) {
                        if (cmd.cmd == KCTP_CMD_RESET_ALL) {
                            DirectLibRequest resetReq;
                            memset(&resetReq, 0, sizeof(resetReq));
                            resetReq.Mode = 3;
                            resetReq.boolean = false;
                            TransmitDirectRequest(connected_sock, resetReq);
                            resetReq.Mode = 1063;
                            TransmitDirectRequest(connected_sock, resetReq);
                            AddLog(cmd.seq, 0, 0, 0, "All features reset");
                        } else {
                            DispatchDirectFeature(connected_sock, cmd.payload.feature_id, cmd.payload.value, cmd.payload.float_val);
                        }

                        auto t1 = std::chrono::steady_clock::now();
                        s_ping_ms.store((int)std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count());

                        // A timed-out request leaves an unread response queued,
                        // so the request/response stream can no longer be trusted.
                        if (!s_link_ok.load()) {
                            AddLog(0, 0, 0, 1, "Direct lib link lost (request timeout)");
                            break;
                        }
                    } else {
                        // Legacy KCTP mode
                        KctpHeader hdr;
                        hdr.magic = KCTP_MAGIC;
                        hdr.seq = cmd.seq;
                        hdr.cmd = cmd.cmd;
                        hdr.payload_size = sizeof(KctpCmdPayload);

                        if (!SendAll(connected_sock, &hdr, sizeof(hdr)) ||
                            !SendAll(connected_sock, &cmd.payload, sizeof(cmd.payload))) {
                            AddLog(cmd.seq, cmd.payload.feature_id, cmd.payload.value, 1, "Socket send failed");
                            break;
                        }

                        KctpHeader resp_hdr;
                        if (RecvExact(connected_sock, &resp_hdr, sizeof(resp_hdr)) && resp_hdr.magic == KCTP_MAGIC) {
                            auto t1 = std::chrono::steady_clock::now();
                            s_ping_ms.store((int)std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count());

                            if (resp_hdr.payload_size == sizeof(KctpRespPayload)) {
                                KctpRespPayload resp;
                                if (RecvExact(connected_sock, &resp, sizeof(resp))) {
                                    AddLog(resp.ack_seq, resp.feature_id, resp.value, resp.status, resp.message);
                                }
                            }
                        } else {
                            AddLog(cmd.seq, cmd.payload.feature_id, cmd.payload.value, 1, "Connection lost during recv");
                            break;
                        }
                    }
                    last_heartbeat = std::chrono::steady_clock::now();
                } else {
                    // KCTP needs an application heartbeat. DirectLib relies on
                    // TCP keepalive instead: an unsolicited Mode=1 request
                    // would queue a full player array and desync the stream.
                    if (proto == BackendProtocol::KctpBridge) {
                        auto now = std::chrono::steady_clock::now();
                        if (std::chrono::duration_cast<std::chrono::milliseconds>(now - last_heartbeat).count() > 2500) {
                            KctpHeader hb;
                            hb.magic = KCTP_MAGIC;
                            hb.seq = s_seq_counter.fetch_add(1);
                            hb.cmd = KCTP_CMD_HEARTBEAT;
                            hb.payload_size = 0;

                            if (SendAll(connected_sock, &hb, sizeof(hb))) {
                                KctpHeader hb_ack;
                                if (!RecvExact(connected_sock, &hb_ack, sizeof(hb_ack)) || hb_ack.magic != KCTP_MAGIC)
                                    break;
                            } else {
                                break;
                            }
                            last_heartbeat = now;
                        }
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(15));
                }
            }

            // Teardown is fully owned by the worker thread.
            {
                std::lock_guard<std::mutex> lock(s_socket_mutex);
                if (s_socket == connected_sock)
                    s_socket = INVALID_SOCKET;
            }
            closesocket(connected_sock);
            connected_sock = INVALID_SOCKET;

            {
                std::lock_guard<std::mutex> q_lock(s_queue_mutex);
                std::queue<OutboundCommand> empty;
                s_outbound_queue.swap(empty);
            }

            s_active_port.store(0);
            s_protocol.store(BackendProtocol::Unknown);
            s_ping_ms.store(-1);
            s_link_ok.store(false);
            s_connect_attempt.store(0);  // fresh retry window after drop
            s_inject_done.store(false);
            s_state.store(s_auto_reconnect.load() ? State::Connecting : State::Disconnected);
            AddLog(0, 0, 0, 1, "Disconnected from Backend");
        }
    }

    void Initialize() {
        if (s_initialized.load()) return;
        WSADATA wsaData;
        WSAStartup(MAKEWORD(2, 2), &wsaData);

        // Ensure payload files are staged so any directory or machine has them immediately
        EnsurePayloadExtracted();

        s_initialized.store(true);
        s_stop_requested.store(false);
        s_worker_thread = std::thread(WorkerThreadLoop);
    }

    void Shutdown() {
        if (!s_initialized.load()) return;
        s_stop_requested.store(true);
        Disconnect();
        if (s_worker_thread.joinable()) {
            s_worker_thread.join();
        }
        WSACleanup();
        s_initialized.store(false);
    }

    void Connect(const std::string& host, int port, bool allow_inject) {
        if (!s_initialized.load()) Initialize();
        {
            std::lock_guard<std::mutex> lock(s_conn_mutex);
            s_target_ip = host.empty() ? "127.0.0.1" : host;
            s_port = (port > 0) ? port : KCTP_DEFAULT_PORT;
        }

        s_auto_reconnect.store(true);
        if (allow_inject)
            s_inject_requested.store(true);

        // Reset per-session counters on every explicit Connect() so we always
        // get a fresh 12-retry window and ADB inject is allowed once again.
        s_connect_attempt.store(0);
        s_inject_done.store(false);
        s_last_wait_log_ms = 0;

        if (s_state.load() != State::Connected) {
            s_state.store(State::Connecting);
            AddLog(0, 0, 0, 0, "Initiating direct connection to " + s_target_ip + ":" + std::to_string(s_port) + "...");
        }
    }

    void Disconnect() {
        s_auto_reconnect.store(false);
        s_inject_requested.store(false);

        // Only wake the worker's blocking recv; the worker is the sole owner
        // of closesocket(), which removes the UI/worker handle race.
        {
            std::lock_guard<std::mutex> lock(s_socket_mutex);
            if (s_socket != INVALID_SOCKET)
                shutdown(s_socket, SD_BOTH);
        }

        s_active_port.store(0);
        s_protocol.store(BackendProtocol::Unknown);
        s_state.store(State::Disconnected);
        s_ping_ms.store(-1);

        std::lock_guard<std::mutex> q_lock(s_queue_mutex);
        std::queue<OutboundCommand> empty;
        s_outbound_queue.swap(empty);
    }

    void SetAutoReconnect(bool enable) {
        s_auto_reconnect.store(enable);
        // Only restart reconnect cycle when transitioning to enabled AND
        // we were previously connected (drop recovery). Never auto-start
        // from cold Disconnected/Error state — user must click Connect.
        if (!enable && s_state.load() == State::Connecting) {
            s_state.store(State::Disconnected);
        }
    }

    State GetState() {
        return s_state.load();
    }

    const char* GetStateLabel() {
        switch (s_state.load()) {
            case State::Disconnected: return "DISCONNECTED";
            case State::Connecting:   return "CONNECTING...";
            case State::Connected: {
                if (s_protocol.load() == BackendProtocol::DirectLib) {
                    return "CONNECTED (DIRECT LIB)";
                } else {
                    return "CONNECTED (BRIDGE)";
                }
            }
            case State::Error:        return "CONNECTION ERROR";
            default:                  return "UNKNOWN";
        }
    }

    bool IsConnected() {
        return s_state.load() == State::Connected;
    }

    bool IsDirectLibMode() {
        return s_protocol.load() == BackendProtocol::DirectLib;
    }

    BackendProtocol GetProtocol() {
        return s_protocol.load();
    }

    int GetPingMs() {
        return s_ping_ms.load();
    }

    int GetActivePort() {
        return s_active_port.load();
    }

    void SetTargetPort(int port) {
        std::lock_guard<std::mutex> lock(s_conn_mutex);
        if (port > 0 && port <= 65535) {
            s_port = port;
        }
    }

    void SetTargetHost(const std::string& host) {
        std::lock_guard<std::mutex> lock(s_conn_mutex);
        if (!host.empty()) {
            s_target_ip = host;
        }
    }

    int GetTargetPort() {
        std::lock_guard<std::mutex> lock(s_conn_mutex);
        return s_port;
    }

    std::string GetLastMessage() {
        std::lock_guard<std::mutex> lock(s_log_mutex);
        return s_last_message;
    }

    std::vector<StatusLog> GetRecentLogs(int max_count) {
        std::lock_guard<std::mutex> lock(s_log_mutex);
        std::vector<StatusLog> res;
        int start = (int)s_status_logs.size() - max_count;
        if (start < 0) start = 0;
        for (size_t i = start; i < s_status_logs.size(); i++) {
            res.push_back(s_status_logs[i]);
        }
        return res;
    }

    bool SendFeature(int feature_id, int value, float float_val) {
        if (!IsConnected()) {
            AddLog(0, feature_id, value, 1, "Cannot send command: Backend not connected");
            return false;
        }

        OutboundCommand cmd;
        cmd.seq = s_seq_counter.fetch_add(1);
        cmd.cmd = KCTP_CMD_SET_FEATURE;
        cmd.payload.feature_id = feature_id;
        cmd.payload.value = value;
        cmd.payload.float_val = float_val;

        std::lock_guard<std::mutex> lock(s_queue_mutex);
        s_outbound_queue.push(cmd);
        return true;
    }

    bool SendResetAll() {
        if (!IsConnected()) return false;
        OutboundCommand cmd;
        cmd.seq = s_seq_counter.fetch_add(1);
        cmd.cmd = KCTP_CMD_RESET_ALL;
        memset(&cmd.payload, 0, sizeof(cmd.payload));

        std::lock_guard<std::mutex> lock(s_queue_mutex);
        s_outbound_queue.push(cmd);
        return true;
    }

    bool SendPing() {
        if (!IsConnected()) return false;
        OutboundCommand cmd;
        cmd.seq = s_seq_counter.fetch_add(1);
        cmd.cmd = KCTP_CMD_PING;
        memset(&cmd.payload, 0, sizeof(cmd.payload));

        std::lock_guard<std::mutex> lock(s_queue_mutex);
        s_outbound_queue.push(cmd);
        return true;
    }
}
