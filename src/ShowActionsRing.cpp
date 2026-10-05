#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <winsock2.h>
#include <windows.h>
#include <winhttp.h>
#include <iphlpapi.h>
#include <tlhelp32.h>
#include <shellapi.h>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
#include "Json.h"
#include "RelayExpression.h"

namespace {
constexpr INTERNET_PORT kPort = 19222;
constexpr size_t kMaxReply = 1024 * 1024;

class Handle {
public:
    HANDLE value;
    explicit Handle(HANDLE handle = nullptr) : value(handle) {}
    ~Handle() { if (value && value != INVALID_HANDLE_VALUE) CloseHandle(value); }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
};
class HttpHandle {
public:
    HINTERNET value;
    explicit HttpHandle(HINTERNET handle) : value(handle) { if (!value) throw std::runtime_error("Could not initialize the Options+ connection."); }
    ~HttpHandle() { WinHttpCloseHandle(value); }
    HttpHandle(const HttpHandle&) = delete;
    HttpHandle& operator=(const HttpHandle&) = delete;
};

std::wstring wide(const std::string& text) {
    int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring result(length, L'\0');
    if (length) MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), result.data(), length);
    return result;
}
void check(BOOL ok, const char* message) {
    if (!ok) throw std::runtime_error(std::string(message) + " (Windows error " + std::to_string(GetLastError()) + ").");
}
std::wstring processPath(HANDLE process) {
    std::wstring path(32768, L'\0');
    DWORD length = static_cast<DWORD>(path.size());
    if (!QueryFullProcessImageNameW(process, 0, path.data(), &length)) return {};
    path.resize(length);
    return path;
}
std::wstring optionsPath() {
    wchar_t folder[32768]{};
    DWORD length = GetEnvironmentVariableW(L"ProgramW6432", folder, 32768);
    if (!length || length >= 32768) length = GetEnvironmentVariableW(L"ProgramFiles", folder, 32768);
    if (!length || length >= 32768) throw std::runtime_error("Could not locate Program Files.");
    std::wstring path = std::wstring(folder) + L"\\LogiOptionsPlus\\logioptionsplus.exe";
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) throw std::runtime_error("Logi Options+ is not installed in Program Files.");
    return path;
}
bool sameSession(DWORD pid) {
    DWORD ownSession = 0, otherSession = 0;
    return ProcessIdToSessionId(GetCurrentProcessId(), &ownSession) && ProcessIdToSessionId(pid, &otherSession) && ownSession == otherSession;
}

// Do not connect to an unrelated browser or another user's debugging endpoint.
bool bridgeListening(const std::wstring& executable) {
    ULONG size = 0;
    DWORD status = GetExtendedTcpTable(nullptr, &size, FALSE, AF_INET, TCP_TABLE_OWNER_PID_LISTENER, 0);
    if (status != ERROR_INSUFFICIENT_BUFFER) throw std::runtime_error("Could not inspect the local Options+ port.");
    std::vector<unsigned char> buffer(size);
    status = GetExtendedTcpTable(buffer.data(), &size, FALSE, AF_INET, TCP_TABLE_OWNER_PID_LISTENER, 0);
    if (status == ERROR_INSUFFICIENT_BUFFER) { buffer.resize(size); status = GetExtendedTcpTable(buffer.data(), &size, FALSE, AF_INET, TCP_TABLE_OWNER_PID_LISTENER, 0); }
    if (status != NO_ERROR) throw std::runtime_error("Could not inspect the local Options+ port.");
    auto* table = reinterpret_cast<MIB_TCPTABLE_OWNER_PID*>(buffer.data());
    bool found = false;
    for (DWORD i = 0; i < table->dwNumEntries; ++i) {
        const auto& row = table->table[i];
        if (ntohs(static_cast<u_short>(row.dwLocalPort)) != kPort) continue;
        Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, row.dwOwningPid));
        if (row.dwLocalAddr != htonl(INADDR_LOOPBACK) || !sameSession(row.dwOwningPid) ||
            !process.value || _wcsicmp(processPath(process.value).c_str(), executable.c_str()) != 0)
            throw std::runtime_error("Port 19222 is in use by another program or is not restricted to localhost. Close that listener and retry.");
        found = true;
    }
    return found;
}

void startBridge(const std::wstring& executable) {
    // The Electron single-instance lock ignores new flags while the UI is running.
    // Restart only the matching UI processes in this session, never the agent/updater.
    Handle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    if (snapshot.value == INVALID_HANDLE_VALUE) throw std::runtime_error("Could not inspect Options+ processes.");
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    if (Process32FirstW(snapshot.value, &entry)) do {
        if (_wcsicmp(entry.szExeFile, L"logioptionsplus.exe") != 0 || !sameSession(entry.th32ProcessID)) continue;
        Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE | SYNCHRONIZE, FALSE, entry.th32ProcessID));
        if (!process.value || _wcsicmp(processPath(process.value).c_str(), executable.c_str()) != 0) continue;
        check(TerminateProcess(process.value, 0), "Could not restart the Options+ interface");
        if (WaitForSingleObject(process.value, 3000) == WAIT_TIMEOUT) throw std::runtime_error("Options+ did not close. Close its interface and retry.");
    } while (Process32NextW(snapshot.value, &entry));
    std::wstring command = L"\"" + executable + L"\" --remote-debugging-address=127.0.0.1 --remote-debugging-port=19222";
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESHOWWINDOW;
    startup.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION info{};
    check(CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &info), "Could not start the Options+ interface");
    Handle process(info.hProcess), thread(info.hThread);
}

void sendRequest(HINTERNET request) {
    DWORD redirects = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    check(WinHttpSetOption(request, WINHTTP_OPTION_REDIRECT_POLICY, &redirects, sizeof(redirects)), "Could not restrict the local request");
    check(WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0), "Could not contact the Options+ interface");
    check(WinHttpReceiveResponse(request, nullptr), "No response from the Options+ interface");
}
DWORD httpStatus(HINTERNET request) {
    DWORD status = 0, length = sizeof(status);
    check(WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &length, WINHTTP_NO_HEADER_INDEX), "Could not read the local response");
    return status;
}
std::string readBody(HINTERNET request) {
    std::string body;
    char buffer[8192];
    for (;;) {
        DWORD bytes = 0;
        check(WinHttpReadData(request, buffer, sizeof(buffer), &bytes), "Could not read the Options+ interface response");
        if (!bytes) return body;
        if (body.size() + bytes > kMaxReply) throw std::runtime_error("Options+ returned an oversized response.");
        body.append(buffer, bytes);
    }
}
std::wstring pagePath(HINTERNET connection) {
    HttpHandle request(WinHttpOpenRequest(connection, L"GET", L"/json/list", nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, 0));
    sendRequest(request.value);
    if (httpStatus(request.value) != 200) throw std::runtime_error("Options+ DevTools page discovery failed.");
    auto pages = json::parse(readBody(request.value));
    if (pages.type != json::Value::Type::Array) throw std::runtime_error("Invalid Options+ page list.");
    for (const auto& page : pages.items) {
        const std::string& url = page["url"].text;
        if (page["type"].text != "page" || page["title"].text != "Logi Options+" || url.rfind("file:///", 0) != 0 || url.find("/LogiOptionsPlus/resources/app.asar/index.html") == std::string::npos) continue;
        const std::string prefix = "ws://127.0.0.1:19222/devtools/page/";
        const std::string& socket = page["webSocketDebuggerUrl"].text;
        if (socket.rfind(prefix, 0) != 0 || socket.size() > 512) throw std::runtime_error("Options+ returned an unexpected debugging address.");
        std::string path = socket.substr(std::string("ws://127.0.0.1:19222").size());
        if (path.find_first_of("\r\n?#") != std::string::npos) throw std::runtime_error("Invalid Options+ debugging path.");
        return wide(path);
    }
    return {};
}

// WinHTTP's HTTP receive timeout does not bound WebSocket receives. Closing the
// socket from this watchdog cancels a pending receive without leaving a worker.
class TimedSocket {
    HINTERNET socket;
    std::mutex mutex;
    std::condition_variable condition;
    bool done = false;
    std::thread watchdog;
public:
    explicit TimedSocket(HINTERNET handle) : socket(handle) {
        if (!socket) throw std::runtime_error("Could not open the Options+ WebSocket.");
        watchdog = std::thread([this] {
            std::unique_lock<std::mutex> lock(mutex);
            if (!condition.wait_for(lock, std::chrono::seconds(10), [this] { return done; })) {
                WinHttpCloseHandle(socket);
                socket = nullptr;
            }
        });
    }
    ~TimedSocket() {
        { std::lock_guard<std::mutex> lock(mutex); done = true; }
        condition.notify_one();
        watchdog.join();
        if (socket) WinHttpCloseHandle(socket);
    }
    HINTERNET get() { std::lock_guard<std::mutex> lock(mutex); return socket; }
    TimedSocket(const TimedSocket&) = delete;
    TimedSocket& operator=(const TimedSocket&) = delete;
};
json::Value showRing(HINTERNET connection, const std::wstring& path) {
    HttpHandle upgrade(WinHttpOpenRequest(connection, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, 0));
    check(WinHttpSetOption(upgrade.value, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0), "Could not initialize the Options+ WebSocket");
    sendRequest(upgrade.value);
    if (httpStatus(upgrade.value) != 101) throw std::runtime_error("Options+ rejected the local WebSocket connection.");
    TimedSocket socket(WinHttpWebSocketCompleteUpgrade(upgrade.value, 0));
    std::string message = "{\"id\":1,\"method\":\"Runtime.evaluate\",\"params\":{\"awaitPromise\":true,\"returnByValue\":true,\"expression\":" + json::quote(kRelayExpression) + "}}";
    DWORD status = WinHttpWebSocketSend(socket.get(), WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, message.data(), static_cast<DWORD>(message.size()));
    if (status != NO_ERROR) throw std::runtime_error("Could not send the Actions Ring request.");
    std::string reply;
    for (;;) {
        char buffer[8192];
        DWORD received = 0;
        WINHTTP_WEB_SOCKET_BUFFER_TYPE type;
        status = WinHttpWebSocketReceive(socket.get(), buffer, sizeof(buffer), &received, &type);
        if (status != NO_ERROR) throw std::runtime_error("The Options+ connection timed out or closed. Please retry.");
        if (type != WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE && type != WINHTTP_WEB_SOCKET_UTF8_FRAGMENT_BUFFER_TYPE) throw std::runtime_error("Options+ closed the connection or returned a non-text response.");
        if (reply.size() + received > kMaxReply) throw std::runtime_error("Options+ returned an oversized WebSocket response.");
        reply.append(buffer, received);
        if (type == WINHTTP_WEB_SOCKET_UTF8_FRAGMENT_BUFFER_TYPE) continue;
        auto response = json::parse(reply);
        reply.clear();
        if (response["id"].type != json::Value::Type::Number || response["id"].text != "1") continue;
        if (response["error"].type != json::Value::Type::Null || response["result"]["exceptionDetails"].type != json::Value::Type::Null) throw std::runtime_error("Options+ could not execute its Actions Ring relay. Its internal interface may have changed.");
        const auto& value = response["result"]["result"]["value"];
        if (value.type != json::Value::Type::Object) throw std::runtime_error("Options+ returned no Actions Ring result.");
        return value;
    }
}

std::string run(bool checkOnly) {
    std::wstring executable = optionsPath();
    bool listening = bridgeListening(executable);
    if (!listening && checkOnly) throw std::runtime_error("The Options+ relay is not running. Run ShowActionsRing normally to start it.");
    if (!listening) startBridge(executable);
    HttpHandle session(WinHttpOpen(L"ShowActionsRing/2.0", WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    check(WinHttpSetTimeouts(session.value, 1000, 1000, 2000, 2000), "Could not set connection timeouts");
    HttpHandle connection(WinHttpConnect(session.value, L"127.0.0.1", kPort, 0));
    ULONGLONG deadline = GetTickCount64() + 30000;
    std::string lastError = "Options+ did not finish starting within 30 seconds.";
    while (GetTickCount64() < deadline) {
        if (!bridgeListening(executable)) { Sleep(200); continue; }
        std::wstring path;
        try { path = pagePath(connection.value); }
        catch (const std::exception& error) { lastError = error.what(); Sleep(200); continue; }
        if (path.empty()) { Sleep(200); continue; }
        if (checkOnly) return "READY: Options+ relay is listening on 127.0.0.1:19222.";
        auto result = showRing(connection.value, path);
        if (result["ok"].type == json::Value::Type::Boolean && result["ok"].text == "true" && result["code"].text == "SUCCESS") return "SUCCESS: Options+ accepted the Actions Ring request.";
        if (result["code"].text == "NOT_READY") { Sleep(200); continue; }
        throw std::runtime_error("Options+ could not show Actions Ring: " + result["code"].text + ". " + result["detail"].text);
    }
    throw std::runtime_error(lastError);
}

void writeResult(const std::string& message) {
    wchar_t temp[MAX_PATH]{};
    DWORD size = GetTempPathW(MAX_PATH, temp);
    if (size && size < MAX_PATH) {
        std::wstring path = std::wstring(temp) + L"ShowActionsRing.log";
        Handle file(CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr));
        if (file.value != INVALID_HANDLE_VALUE) { std::string text = message + "\r\n"; DWORD written = 0; WriteFile(file.value, text.data(), static_cast<DWORD>(text.size()), &written, nullptr); }
    }
}
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    int count = 0;
    LPWSTR* args = CommandLineToArgvW(GetCommandLineW(), &count);
    bool checkOnly = false, quiet = false;
    for (int i = 1; args && i < count; ++i) {
        if (wcscmp(args[i], L"--check") == 0) checkOnly = true;
        if (wcscmp(args[i], L"--quiet") == 0) quiet = true;
    }
    if (args) LocalFree(args);
    try {
        Handle mutex(CreateMutexW(nullptr, FALSE, L"Local\\ShowActionsRing.Launch"));
        if (!mutex.value) throw std::runtime_error("Could not create the Actions Ring launch lock.");
        DWORD lock = WaitForSingleObject(mutex.value, 0);
        if (lock == WAIT_TIMEOUT) return 0; // Ignore repeated presses while one launch is in progress.
        if (lock != WAIT_OBJECT_0 && lock != WAIT_ABANDONED) throw std::runtime_error("Could not acquire the Actions Ring launch lock.");
        try { writeResult(run(checkOnly)); }
        catch (...) { ReleaseMutex(mutex.value); throw; }
        ReleaseMutex(mutex.value);
        return 0;
    } catch (const std::exception& error) {
        writeResult(std::string("ERROR: ") + error.what());
        if (!quiet) MessageBoxW(nullptr, wide(std::string(error.what()) + "\n\nDetails: %TEMP%\\ShowActionsRing.log").c_str(), L"ShowActionsRing", MB_OK | MB_ICONERROR);
        return 1;
    }
}
