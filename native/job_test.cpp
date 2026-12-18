// job_test.exe <grab-engine.exe> [<request.json> cancel|finish|drop]
// Talks to the real engine. Without a request file it needs no network, yt-dlp or Adobe SDK.
#include "job.h"

#include <cstdio>
#include <cstdlib>
#include <stdexcept>

static void expect(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) std::exit(1);
}
static bool has(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }
static std::string finish(Job& job, int seconds = 10) {
    std::string all;
    for (int i = 0; i < seconds * 50; ++i) {
        const bool running = job.running();
        all += job.read();
        if (!running) return all;
        Sleep(20);
    }
    expect(false, "the engine stops in time");
    return all;
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) return 2;
    const std::wstring exe = argv[1], download = L"download --cancel-on-eof";
    if (argc == 4) {
        FILE* file = _wfopen(argv[2], L"rb");
        if (!file) return 2;
        std::string request(4096, '\0');
        request.resize(std::fread(request.data(), 1, request.size(), file));
        std::fclose(file);
        const std::wstring mode = argv[3];
        if (mode == L"drop") {
            // Leaves the engine without a host, as after a crash of Premiere.
            Job job(exe, download, request);
            Sleep(4000);
            expect(job.running(), "the download is active before the host disappears");
            return 0;
        }
        Job job(exe, download, request);
        if (mode == L"cancel") {
            Sleep(4000);
            job.cancel();
        }
        const std::string all = finish(job, 100);
        std::printf("%s", all.c_str());
        expect(has(all, mode == L"cancel" ? "\"code\":\"cancelled\"" : "\"event\":\"done\""), "live download");
        return 0;
    }
    {
        Job job(exe, L"version", "");
        expect(has(finish(job), "\"protocol\":1"), "the engine speaks protocol 1");
    }
    {
        Job job(exe, download, R"({"url":"https://example.com","folder":"C:\\x"})");
        expect(has(finish(job), "\"code\":\"unsupported_url\""), "an error arrives as a code");
    }
    {
        Job job(exe, download, "{");
        expect(has(finish(job), "\"code\":\"invalid_request\""), "a broken request does not hang");
    }
    {
        bool failed = false;
        try {
            Job job(L"C:\\missing\\grab-engine.exe", L"version", "");
        } catch (const std::runtime_error& e) {
            failed = has(e.what(), "error 3") || has(e.what(), "error 2");
        }
        expect(failed, "a missing engine is reported");
    }
    expect(enginePath().find(L"\\MediaTools\\grab-engine.exe") != std::wstring::npos, "the engine path is known");
}
