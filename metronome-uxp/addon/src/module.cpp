// Copyright (C) 2026 Lucas Ho
// SPDX-License-Identifier: AGPL-3.0-or-later

#include <cmath>
#include <cstring>
#include <exception>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>

#include "utilities/UxpAddon.h"
#include "utilities/UxpTask.h"
#include "utilities/UxpValue.h"

#include "AudioDecoder.h"
#include "BeatAnalyzer.h"

namespace {

constexpr const char* kAddonVersion = "2.0.0";

struct AnalyzeRequest {
    std::string path;
    double startSec = 0;
    double endSec = 0;
    metronome::BeatParams params;
};

AnalyzeRequest ParseRequest(const Value& options) {
    if (options.GetKind() != Value::Kind::map)
        throw std::runtime_error("analyze_beats expects an options object.");
    const auto& map = options.GetMap();

    auto getNumber = [&map](const char* key, double fallback) {
        auto it = map.find(key);
        if (it == map.end() || it->second.GetKind() != Value::Kind::number) return fallback;
        const double value = it->second.GetNumber();
        return std::isfinite(value) ? value : fallback;
    };
    auto getString = [&map](const char* key, const std::string& fallback) {
        auto it = map.find(key);
        return (it != map.end() && it->second.GetKind() == Value::Kind::string)
                   ? it->second.GetString()
                   : fallback;
    };

    AnalyzeRequest req;
    req.path = getString("path", "");
    if (req.path.empty()) throw std::runtime_error("analyze_beats: 'path' is required.");
    req.startSec = getNumber("startSec", 0);
    req.endSec = getNumber("endSec", 0);
    req.params.method = getString("method", "multifeature");
    req.params.minTempo = static_cast<int>(getNumber("minTempo", 40));
    req.params.maxTempo = static_cast<int>(getNumber("maxTempo", 208));
    return req;
}

Value MakeResult(const metronome::BeatResult& beats) {
    Value result(Value::Kind::map);
    auto& map = result.GetMap();
    map.emplace("bpm", Value(beats.bpm));
    map.emplace("confidence", Value(beats.confidence));
    Value ticks(Value::Kind::list);
    auto& list = ticks.GetList();
    for (float t : beats.ticks) list.emplace_back(Value(static_cast<double>(t)));
    map.emplace("ticks", std::move(ticks));
    return result;
}

addon_value AnalyzeBeats(addon_env env, addon_callback_info info) {
    try {
        addon_value arg1;
        size_t argc = 1;
        Check(UxpAddonApis.uxp_addon_get_cb_info(env, info, &argc, &arg1, nullptr, nullptr));
        if (argc < 1) {
            UxpAddonApis.uxp_addon_throw_error(env, nullptr,
                                               "analyze_beats expects an options object");
            return nullptr;
        }

        auto requestPtr = std::make_shared<AnalyzeRequest>(ParseRequest(Value(env, arg1)));

        auto scriptThreadHandler = [](Task& task, addon_env env, addon_deferred deferred) {
            try {
                HandlerScope scope(env);
                bool isError = false;
                const Value& result = task.GetResult(isError);
                addon_value resultValue = result.Convert(env);
                if (isError)
                    Check(UxpAddonApis.uxp_addon_reject_deferred(env, deferred, resultValue));
                else
                    Check(UxpAddonApis.uxp_addon_resolve_deferred(env, deferred, resultValue));
            } catch (...) {
            }
        };

        auto mainThreadHandler = [requestPtr, scriptThreadHandler](Task& task) {
            try {
                auto taskPtr = task.shared_from_this();
                std::thread([taskPtr, requestPtr, scriptThreadHandler]() {
                    try {
                        auto samples = metronome::decodeAudioSegment(
                            requestPtr->path, requestPtr->startSec, requestPtr->endSec);
                        auto beats = metronome::analyzeBeats(samples, requestPtr->params);
                        taskPtr->SetResult(MakeResult(beats), false);
                    } catch (const std::exception& e) {
                        taskPtr->SetResult(Value(std::string(e.what())), true);
                    } catch (...) {
                        taskPtr->SetResult(Value(std::string("Unknown native analysis error.")),
                                           true);
                    }
                    taskPtr->ScheduleOnScriptingThread(scriptThreadHandler);
                }).detach();
            } catch (...) {
                task.SetResult(Value(std::string("Failed to start analysis thread.")), true);
                task.ScheduleOnScriptingThread(scriptThreadHandler);
            }
        };

        auto task = Task::Create();
        return task->ScheduleOnMainThread(env, mainThreadHandler);
    } catch (...) {
        return CreateErrorFromException(env);
    }
}

addon_value GetVersion(addon_env env, addon_callback_info info) {
    try {
        addon_value message = nullptr;
        Check(UxpAddonApis.uxp_addon_create_string_utf8(env, kAddonVersion,
                                                        strlen(kAddonVersion), &message));
        return message;
    } catch (...) {
        return CreateErrorFromException(env);
    }
}

void RegisterFunction(addon_env env, addon_value exports, const addon_apis& apis,
                      const char* name, addon_callback callback) {
    addon_value fn = nullptr;
    if (apis.uxp_addon_create_function(env, nullptr, 0, callback, nullptr, &fn) != addon_ok)
        apis.uxp_addon_throw_error(env, nullptr, "Unable to wrap native function");
    if (apis.uxp_addon_set_named_property(env, exports, name, fn) != addon_ok)
        apis.uxp_addon_throw_error(env, nullptr, "Unable to populate exports");
}

addon_value Init(addon_env env, addon_value exports, const addon_apis& apis) {
    RegisterFunction(env, exports, apis, "get_version", GetVersion);
    RegisterFunction(env, exports, apis, "analyze_beats", AnalyzeBeats);
    return exports;
}

}

UXP_ADDON_INIT(Init)

void terminate(addon_env env) {
    try {
    } catch (...) {
    }
}

UXP_ADDON_TERMINATE(terminate)
