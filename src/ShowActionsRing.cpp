#include <windows.h>
#include <string>
#include <vector>
#include <cstdint>

namespace {

constexpr wchar_t kPipePrefix[] = L"logitech_kiros_agent-";

void AppendLE32(std::vector<std::uint8_t>& out, std::uint32_t value) {
    out.push_back(static_cast<std::uint8_t>(value & 0xFF));
    out.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFF));
    out.push_back(static_cast<std::uint8_t>((value >> 16) & 0xFF));
    out.push_back(static_cast<std::uint8_t>((value >> 24) & 0xFF));
}

void AppendBE32(std::vector<std::uint8_t>& out, std::uint32_t value) {
    out.push_back(static_cast<std::uint8_t>((value >> 24) & 0xFF));
    out.push_back(static_cast<std::uint8_t>((value >> 16) & 0xFF));
    out.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFF));
    out.push_back(static_cast<std::uint8_t>(value & 0xFF));
}

std::wstring FindOptionsPlusAgentPipe() {
    WIN32_FIND_DATAW findData{};
    HANDLE hFind = FindFirstFileW(LR"(\\.\pipe\*)", &findData);
    if (hFind == INVALID_HANDLE_VALUE) {
        return {};
    }

    std::wstring result;

    do {
        std::wstring name = findData.cFileName;
        if (name.rfind(kPipePrefix, 0) == 0) {
            result = LR"(\\.\pipe\)" + name;
            break;
        }
    } while (FindNextFileW(hFind, &findData));

    FindClose(hFind);
    return result;
}

std::vector<std::uint8_t> BuildFrame(const std::string& json) {
    constexpr char protocol[] = "json";
    constexpr std::uint32_t protocolLength = 4;

    std::vector<std::uint8_t> body;
    body.reserve(4 + protocolLength + 4 + json.size());

    AppendBE32(body, protocolLength);
    body.insert(body.end(), protocol, protocol + protocolLength);
    AppendBE32(body, static_cast<std::uint32_t>(json.size()));
    body.insert(body.end(), json.begin(), json.end());

    std::vector<std::uint8_t> frame;
    frame.reserve(4 + body.size());

    AppendLE32(frame, static_cast<std::uint32_t>(body.size()));
    frame.insert(frame.end(), body.begin(), body.end());

    return frame;
}

bool ShowActionsRing(std::wstring& error) {
    const std::wstring pipeName = FindOptionsPlusAgentPipe();
    if (pipeName.empty()) {
        error = L"Logi Options+ agent Named Pipe was not found.\n\n"
                L"Make sure Logi Options+ is installed and running.";
        return false;
    }

    HANDLE pipe = CreateFileW(
        pipeName.c_str(),
        GENERIC_READ | GENERIC_WRITE,
        0,
        nullptr,
        OPEN_EXISTING,
        0,
        nullptr
    );

    if (pipe == INVALID_HANDLE_VALUE) {
        error = L"Could not open the Logi Options+ agent Named Pipe.";
        return false;
    }

    DWORD mode = PIPE_READMODE_BYTE;
    if (!SetNamedPipeHandleState(pipe, &mode, nullptr, nullptr)) {
        CloseHandle(pipe);
        error = L"Could not configure the Logi Options+ Named Pipe.";
        return false;
    }

    const ULONGLONG id = GetTickCount64();

    const std::string json =
        std::string(R"({"msg_id":")") +
        std::to_string(id) +
        R"(","verb":"SET","path":"/radial_menu/show","payload":{"@type":"type.googleapis.com/logi.protocol.radial_menu.ShowMenu"}})";

    const auto frame = BuildFrame(json);

    DWORD written = 0;
    const BOOL ok = WriteFile(
        pipe,
        frame.data(),
        static_cast<DWORD>(frame.size()),
        &written,
        nullptr
    );

    FlushFileBuffers(pipe);
    CloseHandle(pipe);

    if (!ok || written != frame.size()) {
        error = L"Failed to send the Actions Ring request to Logi Options+.";
        return false;
    }

    return true;
}

} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    std::wstring error;

    if (!ShowActionsRing(error)) {
        MessageBoxW(
            nullptr,
            error.c_str(),
            L"ShowActionsRing",
            MB_OK | MB_ICONERROR
        );
        return 1;
    }

    return 0;
}
