// Glue between the panel and Job. Needs the UXP Hybrid Plugin SDK from Adobe.
//   start(command, request) -> id      command is "download" or "tools"
//   running(id) -> boolean             ask before poll, so the last lines are never lost
//   poll(id) -> string                 new complete lines
//   cancel(id), close(id)
#include "UxpAddon.h"
#include "job.h"

#include <map>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <vector>

namespace {
std::mutex lock;
std::map<int, std::unique_ptr<Job>> jobs;
int lastId = 0;

std::vector<addon_value> arguments(addon_env env, addon_callback_info info, size_t count) {
    std::vector<addon_value> values(count, nullptr);
    size_t got = count;
    Check(UxpAddonApis.uxp_addon_get_cb_info(env, info, &got, values.data(), nullptr, nullptr));
    if (got < count) throw std::runtime_error("Missing argument");
    return values;
}
std::string text(addon_env env, addon_value value) {
    size_t size = 0;
    Check(UxpAddonApis.uxp_addon_get_value_string_utf8(env, value, nullptr, 0, &size));
    std::string result(size + 1, '\0');
    Check(UxpAddonApis.uxp_addon_get_value_string_utf8(env, value, result.data(), size + 1, &size));
    result.resize(size);
    return result;
}
int firstNumber(addon_env env, addon_callback_info info) {
    int32_t result = 0;
    Check(UxpAddonApis.uxp_addon_get_value_int32(env, arguments(env, info, 1)[0], &result));
    return result;
}
Job& job(addon_env env, addon_callback_info info) {
    const auto found = jobs.find(firstNumber(env, info));
    if (found == jobs.end()) throw std::runtime_error("Unknown job");
    return *found->second;
}
addon_value boolean(addon_env env, bool value) {
    addon_value result = nullptr;
    Check(UxpAddonApis.uxp_addon_get_boolean(env, value, &result));
    return result;
}

// Exceptions must not cross into Premiere.
template <addon_value (*F)(addon_env, addon_callback_info)>
addon_value guarded(addon_env env, addon_callback_info info) {
    try {
        std::lock_guard<std::mutex> hold(lock);
        return F(env, info);
    } catch (const std::exception& e) {
        UxpAddonApis.uxp_addon_throw_error(env, nullptr, e.what());
    } catch (...) {
        UxpAddonApis.uxp_addon_throw_error(env, nullptr, "Unknown error");
    }
    return nullptr;
}

addon_value start(addon_env env, addon_callback_info info) {
    const auto args = arguments(env, info, 2);
    const std::string command = text(env, args[0]);
    // The panel can run only the engine and only these commands.
    const wchar_t* line = command == "download" ? L"download --cancel-on-eof"
                          : command == "tools"  ? L"tools"
                                                : nullptr;
    if (!line) throw std::runtime_error("Unknown command");
    auto created = std::make_unique<Job>(enginePath(), line, text(env, args[1]));
    const int id = ++lastId;
    jobs[id] = std::move(created);
    addon_value result = nullptr;
    Check(UxpAddonApis.uxp_addon_create_double(env, id, &result));
    return result;
}
addon_value running(addon_env env, addon_callback_info info) {
    return boolean(env, job(env, info).running());
}
addon_value poll(addon_env env, addon_callback_info info) {
    const std::string lines = job(env, info).read();
    addon_value result = nullptr;
    Check(UxpAddonApis.uxp_addon_create_string_utf8(env, lines.data(), lines.size(), &result));
    return result;
}
addon_value cancel(addon_env env, addon_callback_info info) {
    job(env, info).cancel();
    return boolean(env, true);
}
addon_value closeJob(addon_env env, addon_callback_info info) {
    return boolean(env, jobs.erase(firstNumber(env, info)) > 0);
}

addon_value init(addon_env env, addon_value exports, const addon_apis& apis) {
    const auto add = [&](const char* name, auto callback) {
        addon_value function = nullptr;
        if (apis.uxp_addon_create_function(env, nullptr, 0, callback, nullptr, &function) != addon_ok ||
            apis.uxp_addon_set_named_property(env, exports, name, function) != addon_ok)
            apis.uxp_addon_throw_error(env, nullptr, "Cannot register the addon");
    };
    add("start", &guarded<start>);
    add("running", &guarded<running>);
    add("poll", &guarded<poll>);
    add("cancel", &guarded<cancel>);
    add("close", &guarded<closeJob>);
    return exports;
}
void terminate(addon_env) {
    std::lock_guard<std::mutex> hold(lock);
    jobs.clear();
}
}  // namespace

UXP_ADDON_INIT(init)
UXP_ADDON_TERMINATE(terminate)
