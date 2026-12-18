// Runs grab-engine.exe without a console window. Knows nothing about Adobe, so it is tested alone.
#pragma once
#include <windows.h>

#include <string>

class Job {
public:
    // Starts the engine and sends the request line. Throws std::runtime_error.
    Job(const std::wstring& exe, const std::wstring& arguments, const std::string& request);
    // Closing stdin makes the engine stop yt-dlp and FFmpeg by itself (--cancel-on-eof).
    ~Job();
    Job(const Job&) = delete;
    Job& operator=(const Job&) = delete;

    // Complete UTF-8 lines printed since the last call. Never blocks.
    std::string read();
    bool running() const;
    void cancel();

private:
    void send(const std::string& line);
    HANDLE process_ = nullptr, input_ = nullptr, output_ = nullptr;
    std::string buffer_;
};

// %LOCALAPPDATA%\MediaTools\grab-engine.exe
std::wstring enginePath();
