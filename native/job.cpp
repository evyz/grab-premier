#include "job.h"

#include <shlobj.h>

#include <stdexcept>
#include <vector>

namespace {
void close(HANDLE& h) {
    if (h && h != INVALID_HANDLE_VALUE) CloseHandle(h);
    h = nullptr;
}
[[noreturn]] void fail(const char* what) {
    const DWORD code = GetLastError();
    throw std::runtime_error(std::string(what) + ", Windows error " + std::to_string(code));
}
}  // namespace

Job::Job(const std::wstring& exe, const std::wstring& arguments, const std::string& request) {
    SECURITY_ATTRIBUTES inherit{sizeof(inherit), nullptr, TRUE};
    HANDLE childIn = nullptr, childOut = nullptr, nul = nullptr;
    auto cleanup = [&] {
        close(childIn);
        close(childOut);
        close(nul);
    };
    try {
        // The buffer is larger than any request, so writing does not wait for the engine.
        if (!CreatePipe(&childIn, &input_, &inherit, 1 << 16)) fail("Cannot create a pipe");
        if (!CreatePipe(&output_, &childOut, &inherit, 1 << 16)) fail("Cannot create a pipe");
        SetHandleInformation(input_, HANDLE_FLAG_INHERIT, 0);
        SetHandleInformation(output_, HANDLE_FLAG_INHERIT, 0);
        nul = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit,
                          OPEN_EXISTING, 0, nullptr);
        if (nul == INVALID_HANDLE_VALUE) fail("Cannot open NUL");

        // Pass only these three handles. Otherwise the engine would inherit open files of Premiere.
        HANDLE handles[] = {childIn, childOut, nul};
        SIZE_T size = 0;
        InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
        std::vector<char> memory(size);
        STARTUPINFOEXW start{};
        start.StartupInfo.cb = sizeof(start);
        start.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
        start.StartupInfo.hStdInput = childIn;
        start.StartupInfo.hStdOutput = childOut;
        start.StartupInfo.hStdError = nul;
        start.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(memory.data());
        if (!InitializeProcThreadAttributeList(start.lpAttributeList, 1, 0, &size) ||
            !UpdateProcThreadAttribute(start.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                       handles, sizeof(handles), nullptr, nullptr))
            fail("Cannot prepare the engine");

        std::wstring line = L"\"" + exe + L"\" " + arguments;
        PROCESS_INFORMATION info{};
        const BOOL ok = CreateProcessW(exe.c_str(), line.data(), nullptr, nullptr, TRUE,
                                       CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT, nullptr,
                                       nullptr, &start.StartupInfo, &info);
        const DWORD error = GetLastError();
        DeleteProcThreadAttributeList(start.lpAttributeList);
        if (!ok) {
            SetLastError(error);
            fail("Cannot start grab-engine.exe");
        }
        CloseHandle(info.hThread);
        process_ = info.hProcess;
    } catch (...) {
        cleanup();
        close(input_);
        close(output_);
        throw;
    }
    cleanup();
    send(request);
}

Job::~Job() {
    close(input_);
    close(output_);
    close(process_);
}

void Job::send(const std::string& line) {
    const std::string text = line + "\n";
    DWORD written = 0;
    WriteFile(input_, text.data(), static_cast<DWORD>(text.size()), &written, nullptr);
}

void Job::cancel() { send("cancel"); }

bool Job::running() const { return WaitForSingleObject(process_, 0) == WAIT_TIMEOUT; }

std::string Job::read() {
    DWORD available = 0;
    while (PeekNamedPipe(output_, nullptr, 0, nullptr, &available, nullptr) && available) {
        std::string part(available, '\0');
        DWORD got = 0;
        if (!ReadFile(output_, part.data(), available, &got, nullptr)) break;
        buffer_.append(part, 0, got);
    }
    // Keep an unfinished line: it may end in the middle of a UTF-8 character.
    const size_t end = buffer_.rfind('\n');
    if (end == std::string::npos) return {};
    std::string lines = buffer_.substr(0, end + 1);
    buffer_.erase(0, end + 1);
    return lines;
}

std::wstring enginePath() {
    PWSTR folder = nullptr;
    std::wstring path;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &folder)))
        path = std::wstring(folder) + L"\\MediaTools\\grab-engine.exe";
    CoTaskMemFree(folder);
    return path;
}
