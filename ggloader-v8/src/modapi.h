#pragma once
#include <stddef.h>
// Інтерфейс між лоадером і модами
struct ModApi {
    void (*log)(const char* msg);
    // MethodInfo* або nullptr
    const void* (*find_method)(const char* dll, const char* ns, const char* cls, const char* method, int argc);
    // виклик C#-методу; obj = nullptr для static
    void* (*invoke)(const void* method, void* obj, void** args);
    void* (*new_string)(const char* s);
    // like find_method, but also checks the type of the first parameter (e.g. "System.Type")
    const void* (*find_method_p)(const char* dll, const char* ns, const char* cls,
                                 const char* method, int argc, const char* first_param);
    // System.Type object for a class
    void* (*type_object)(const char* dll, const char* ns, const char* cls);
    // C# string -> UTF-8, returns the length
    int (*to_utf8)(void* str, char* out, int cap);
    // keeps the object from being garbage collected
    void* (*keep)(void* obj);
    // like MSCLoader: <mods>/Assets/<ModID>/ and <mods>/Settings/<ModID>/ (created if missing)
    const char* (*assets_dir)(const char* mod_id);
    const char* (*settings_dir)(const char* mod_id);
    // Налаштування мода у вкладці Settings меню лоадера. Значення зберігає лоадер (ggloader.cfg).
    // Повертають поточне значення: для toggle 0/1, для choice індекс варіанта.
    // options: варіанти через '|', наприклад "Low|Medium|High"
    int (*setting_toggle)(const char* mod_id, const char* key, const char* title, int def);
    int (*setting_choice)(const char* mod_id, const char* key, const char* title, const char* options, int def);
    // поточне значення налаштування, -1 якщо такого немає
    int (*setting_get)(const char* mod_id, const char* key);
};
// Мод експортує: mod_init (обов'язково), mod_update (кожен кадр, за бажанням)
#define MOD_EXPORT extern "C" __attribute__((visibility("default")))
