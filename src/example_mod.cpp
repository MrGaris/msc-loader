// Приклад: знімає ліміт і ставить 60 FPS
#include "modapi.h"
static const ModApi* api;
static const void* setFps;
static int frames;

MOD_EXPORT void mod_init(const ModApi* a) {
    api = a;
    setFps = api->find_method("UnityEngine.CoreModule.dll", "UnityEngine", "Application",
                              "set_targetFrameRate", 1);
    api->log(setFps ? "fps mod ready" : "fps mod: method not found");
}

MOD_EXPORT const char* mod_info() {
    return "FPS 60|1.0|MrGaris|Keeps the frame rate limit at 60 FPS";
}

MOD_EXPORT void mod_update() {
    if (++frames % 120) return;   // гра може перезаписувати, тому повторюємо
    int fps = 60;
    void* args[] = { &fps };
    api->invoke(setFps, nullptr, args);
}
