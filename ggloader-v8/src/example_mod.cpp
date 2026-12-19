// Приклад мода з налаштуванням у меню лоадера: вибір ліміту FPS (Settings -> Target FPS)
#include "modapi.h"
static const ModApi* api;
static const void* setFps;
static int frames, choice = 1;
static const int VALUES[] = { 30, 60, 90, 120, -1 };   // -1 = без обмеження (за замовчуванням платформи)

MOD_EXPORT void mod_init(const ModApi* a) {
    api = a;
    setFps = api->find_method("UnityEngine.CoreModule.dll", "UnityEngine", "Application",
                              "set_targetFrameRate", 1);
    choice = api->setting_choice("fpsmod", "target", "Target FPS", "30|60|90|120|Unlimited", 1);
    api->log(setFps ? "fps mod ready" : "fps mod: method not found");
}

MOD_EXPORT const char* mod_info() {
    return "FPS limit|1.1|MrGaris|Sets the frame rate limit (choose it in Settings)";
}

MOD_EXPORT void mod_update() {
    if (++frames % 60) return;   // гра може перезаписувати ліміт, тому повторюємо
    int c = api->setting_get("fpsmod", "target");
    if (c >= 0 && c < 5) choice = c;
    int fps = VALUES[choice];
    void* args[] = { &fps };
    api->invoke(setFps, nullptr, args);
}
