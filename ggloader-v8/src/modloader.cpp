#include <android/log.h>
#include <dirent.h>
#include <dlfcn.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cstdint>
#include <cstdarg>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>
#include "And64InlineHook.hpp"
#include "modapi.h"

static std::string logPath;
// лог іде і в logcat, і у файл Android/data/<гра>/files/ggloader.log
static void log_line(const char* fmt, ...) {
    char text[1024];
    va_list args;
    va_start(args, fmt);
    vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);
    __android_log_print(ANDROID_LOG_INFO, "MSCModLoader", "%s", text);
    if (FILE* f = fopen(logPath.c_str(), "a")) {
        fprintf(f, "%s\n", text);
        fclose(f);
    }
}
#define LOG(...) log_line(__VA_ARGS__)

static void* (*domain_get)();
static const void** (*domain_get_assemblies)(void*, size_t*);
static void* (*assembly_get_image)(const void*);
static const char* (*image_get_name)(void*);
static void* (*class_from_name)(void*, const char*, const char*);
static const void* (*class_get_method)(void*, const char*, int);
static void* (*runtime_invoke)(const void*, void*, void**, void**);
static void* (*string_new)(const char*);

static const char* (*method_get_name)(const void*);

static void api_log(const char* m) { LOG("%s", m); }

static const void* find_method(const char* dll, const char* ns, const char* cls, const char* method, int argc) {
    size_t n = 0;
    const void** list = domain_get_assemblies(domain_get(), &n);
    for (size_t i = 0; i < n; i++) {
        void* img = assembly_get_image(list[i]);
        if (strcmp(image_get_name(img), dll) != 0) continue;
        void* k = class_from_name(img, ns, cls);
        return k ? class_get_method(k, method, argc) : nullptr;
    }
    return nullptr;
}

static void* invoke(const void* m, void* obj, void** args) {
    if (!m) return nullptr;
    void* exc = nullptr;
    void* r = runtime_invoke(m, obj, args, &exc);
    if (exc) {
        static int errors;   // do not flood the log file
        if (errors++ < 30) LOG("C# exception in %s", method_get_name(m));
        return nullptr;
    }
    return r;
}

static void* new_string(const char* s) { return string_new(s); }

static const uint16_t* (*string_chars)(void*);
static int (*string_length)(void*);
#include <unordered_map>
#include "ui.h"

static void* (*class_get_methods)(void*, void**);
static unsigned (*method_get_param_count)(const void*);
static const void* (*method_get_param)(const void*, unsigned);
static char* (*type_get_name)(const void*);

static void* find_class(const char* dll, const char* ns, const char* cls) {
    size_t n = 0;
    const void** list = domain_get_assemblies(domain_get(), &n);
    for (size_t i = 0; i < n; i++) {
        void* img = assembly_get_image(list[i]);
        if (!strcmp(image_get_name(img), dll)) return class_from_name(img, ns, cls);
    }
    return nullptr;
}

static const void* find_method_p(const char* dll, const char* ns, const char* cls,
                                 const char* method, int argc, const char* first) {
    void* k = find_class(dll, ns, cls);
    if (!k) return nullptr;
    void* it = nullptr;
    while (const void* m = class_get_methods(k, &it)) {
        if (strcmp(method_get_name(m), method) || (int)method_get_param_count(m) != argc) continue;
        if (!first || !argc) return m;
        char* t = type_get_name(method_get_param(m, 0));
        if (t && !strcmp(t, first)) return m;
    }
    return nullptr;
}

static void* type_object(const char* dll, const char* ns, const char* cls) {
    void* k = find_class(dll, ns, cls);
    return k ? type_get_object(class_get_type(k)) : nullptr;
}

static int to_utf8(void* str, char* out, int cap) {
    if (!str || cap < 1) { if (cap > 0) out[0] = 0; return 0; }
    const uint16_t* c = string_chars(str);
    int len = string_length(str), o = 0;
    for (int i = 0; i < len && o < cap - 4; i++) {
        unsigned u = c[i];
        if (u < 0x80) out[o++] = (char)u;
        else if (u < 0x800) { out[o++] = 0xC0 | (u >> 6); out[o++] = 0x80 | (u & 63); }
        else { out[o++] = 0xE0 | (u >> 12); out[o++] = 0x80 | ((u >> 6) & 63); out[o++] = 0x80 | (u & 63); }
    }
    out[o] = 0;
    return o;
}

static std::string modsRoot;
static std::unordered_map<std::string, int> savedCfg;   // ggloader.cfg: "ui.anim" -> 1, "mod.<id>.<key>" -> значення
static const char* mod_dir(const char* kind, const char* id) {
    static std::string out;
    mkdir((modsRoot + "/" + kind).c_str(), 0770);
    out = modsRoot + "/" + kind + "/" + id;
    mkdir(out.c_str(), 0770);
    return out.c_str();
}
static const char* assets_dir(const char* id) { return mod_dir("Assets", id); }
static const char* settings_dir(const char* id) { return mod_dir("Settings", id); }

static void* api_keep(void* o) { if (o) gchandle_new(o, false); return o; }

// ---- налаштування лоадера й модів: <mods>/ggloader.cfg (key=value) ----
static std::string cfg_path() { return modsRoot + "/ggloader.cfg"; }
static int cfg_get(const char* key, int def) {
    auto it = savedCfg.find(key);
    return it == savedCfg.end() ? def : it->second;
}
static void load_settings() {
    if (FILE* f = fopen(cfg_path().c_str(), "r")) {
        char line[256];
        while (fgets(line, sizeof(line), f)) {
            char* eq = strchr(line, '=');
            if (!eq) continue;
            *eq = 0;
            savedCfg[line] = atoi(eq + 1);
        }
        fclose(f);
    }
    ui::cfg.anim = cfg_get("ui.anim", 1) != 0;
    ui::cfg.dim = cfg_get("ui.dim", 1) != 0;
    ui::cfg.fps = cfg_get("ui.fps", 0) != 0;
    ui::cfg.menuBtn = cfg_get("ui.menubtn", 1) != 0;
    ui::cfg.corner = std::min(3, std::max(0, cfg_get("ui.corner", 0)));
    ui::cfg.size = std::min(2, std::max(0, cfg_get("ui.size", 1)));
}
static void save_settings() {
    savedCfg["ui.anim"] = ui::cfg.anim; savedCfg["ui.dim"] = ui::cfg.dim; savedCfg["ui.fps"] = ui::cfg.fps;
    savedCfg["ui.menubtn"] = ui::cfg.menuBtn; savedCfg["ui.corner"] = ui::cfg.corner; savedCfg["ui.size"] = ui::cfg.size;
    for (auto& s : modSettings) savedCfg["mod." + s.mod + "." + s.key] = s.value;
    if (FILE* f = fopen(cfg_path().c_str(), "w")) {
        for (auto& kv : savedCfg) fprintf(f, "%s=%d\n", kv.first.c_str(), kv.second);
        fclose(f);
    }
}
static int api_setting(const char* mod, const char* key, const char* title, const char* options, int def) {
    if (!mod || !key) return def;
    for (auto& s : modSettings) if (s.mod == mod && s.key == key) return s.value;
    ModSetting st;
    st.mod = mod; st.key = key; st.title = title ? title : key;
    for (const char* p = options; p && *p;) {   // "A|B|C"
        const char* e = strchr(p, '|');
        st.options.push_back(e ? std::string(p, e - p) : std::string(p));
        p = e ? e + 1 : p + strlen(p);
    }
    int maxv = st.options.empty() ? 1 : (int)st.options.size() - 1;
    st.value = std::min(maxv, std::max(0, cfg_get(("mod." + st.mod + "." + st.key).c_str(), def)));
    modSettings.push_back(st);
    return st.value;
}
static int api_setting_toggle(const char* mod, const char* key, const char* title, int def) {
    return api_setting(mod, key, title, nullptr, def);
}
static int api_setting_choice(const char* mod, const char* key, const char* title, const char* options, int def) {
    return api_setting(mod, key, title, options, def);
}
static int api_setting_get(const char* mod, const char* key) {
    if (mod && key)
        for (auto& s : modSettings) if (s.mod == mod && s.key == key) return s.value;
    return -1;
}

static ModApi api = { api_log, find_method, invoke, new_string,
                      find_method_p, type_object, to_utf8, api_keep,
                      assets_dir, settings_dir,
                      api_setting_toggle, api_setting_choice, api_setting_get };

static std::string package_name() {
    char buf[256] = {0};
    FILE* f = fopen("/proc/self/cmdline", "r");
    if (f) { fread(buf, 1, sizeof(buf) - 1, f); fclose(f); }
    return buf;
}

// З /sdcard .so запускати не можна, тому копіюємо в приватну папку
static bool copy_file(const std::string& from, const std::string& to) {
    FILE* in = fopen(from.c_str(), "rb");
    if (!in) return false;
    unlink(to.c_str());
    FILE* out = fopen(to.c_str(), "wb");
    if (!out) { fclose(in); return false; }
    char buf[65536];
    size_t n;
    bool ok = true;
    while ((n = fread(buf, 1, sizeof(buf), in)) > 0)
        if (fwrite(buf, 1, n, out) != n) { ok = false; break; }
    fclose(in);
    if (fclose(out) != 0) ok = false;
    chmod(to.c_str(), 0500);
    return ok;
}

// стан "вимкнено" зберігається між запусками: <mods>/ggloader_state.txt (по імені на рядок)
static std::string state_path() { return modsRoot + "/ggloader_state.txt"; }
static void save_state() {
    FILE* f = fopen(state_path().c_str(), "w");
    if (!f) return;
    for (auto& m : mods)
        if (!m.enabled && !m.locked) fprintf(f, "%s\n", m.name.c_str());
    fclose(f);
}
static void load_state() {
    FILE* f = fopen(state_path().c_str(), "r");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        std::string n = line;
        while (!n.empty() && (n.back() == '\n' || n.back() == '\r')) n.pop_back();
        for (auto& m : mods) if (m.name == n && !m.locked) m.enabled = false;
    }
    fclose(f);
}

static void load_mods() {
    std::string pkg = package_name();
    std::string ext = "/sdcard/Android/data/" + pkg + "/files/mods";
    std::string priv = "/data/data/" + pkg + "/files/mods";
    mkdir(("/data/data/" + pkg + "/files").c_str(), 0700);
    mkdir(priv.c_str(), 0700);
    mkdir(ext.c_str(), 0770);
    modsPath = "Android/data/" + pkg + "/files/mods";
    modsRoot = ext;
    load_settings();
    // files in mods/ and in mods/<ModName>/ (folders Assets and Settings are data, not mods)
    std::vector<std::pair<std::string, std::string>> files;   // folder, file name
    std::vector<std::string> folders = { "" };
    for (size_t f = 0; f < folders.size(); f++) {
        std::string dir = ext + (folders[f].empty() ? "" : "/" + folders[f]);
        DIR* d = opendir(dir.c_str());
        if (!d) { if (f == 0) LOG("no mods folder: %s", ext.c_str()); continue; }
        while (dirent* e = readdir(d)) {
            std::string n = e->d_name;
            if (n == "." || n == "..") continue;
            struct stat st;
            bool isDir = stat((dir + "/" + n).c_str(), &st) == 0 && S_ISDIR(st.st_mode);
            if (isDir) {
                if (f == 0 && n != "Assets" && n != "Settings") folders.push_back(n);
                continue;
            }
            LOG("in mods folder: %s%s", folders[f].empty() ? "" : (folders[f] + "/").c_str(), n.c_str());
            files.push_back({ folders[f], n });
        }
        closedir(d);
    }
    for (auto& file : files) {
        std::string name = file.second;
        std::string src = ext + (file.first.empty() ? "" : "/" + file.first) + "/" + name;
        if (name.size() > 4 && name.substr(name.size() - 4) == ".dll") {
            // PC mod (C#): IL2CPP cannot run managed DLLs, show it in the list as unsupported
            mods.push_back({ name.substr(0, name.size() - 4), "", "", "PC .dll mod: not supported, needs a native port", nullptr, false, true });
            LOG("unsupported PC mod: %s", name.c_str());
            continue;
        }
        if (name.size() < 4 || name.substr(name.size() - 3) != ".so") continue;
        std::string dst = priv + "/" + name;
        if (!copy_file(src, dst)) { LOG("copy failed: %s", name.c_str()); continue; }
        void* h = dlopen(dst.c_str(), RTLD_NOW | RTLD_LOCAL);
        if (!h) { LOG("dlopen %s: %s", name.c_str(), dlerror()); continue; }
        auto init = (void (*)(const ModApi*))dlsym(h, "mod_init");
        if (!init) { LOG("%s: no mod_init", name.c_str()); continue; }
        init(&api);
        // необов'язковий опис: "Назва|Версія|Автор|Опис"
        std::string info = name.substr(0, name.size() - 3);
        if (auto get = (const char* (*)())dlsym(h, "mod_info")) info = get();
        std::string part[4];
        for (size_t i = 0, from = 0; i < 4 && from <= info.size(); i++) {
            size_t to = i < 3 ? info.find('|', from) : std::string::npos;
            if (to == std::string::npos) to = info.size();
            part[i] = info.substr(from, to - from);
            from = to + 1;
        }
        mods.push_back({ part[0], part[1], part[2], part[3],
                         (void (*)())dlsym(h, "mod_update"), true });
        LOG("loaded %s", name.c_str());
    }
    load_state();
}

// Unity викликає це щокадру на головному потоці
static void (*orig_render)(const void*);
static void hk_render(const void* mi) {
    static bool first = true;
    if (first) { first = false; LOG("first frame"); }
    for (auto& m : mods)
        if (m.enabled && m.update) m.update();
    ui::tick();
    orig_render(mi);
}

// Перший виклик після ініціалізації il2cpp: ми вже на головному потоці
static void* (*orig_invoke)(const void*, void*, void**, void**);
static void* hk_invoke(const void* m, void* obj, void** args, void** exc) {
    static bool done = false, busy = false;
    if (!done && !busy) {
        busy = true;
        const void* canvas = find_method("UnityEngine.UIModule.dll", "UnityEngine", "Canvas",
                                         "SendWillRenderCanvases", 0);
        if (canvas) {
            done = true;
            A64HookFunction(*(void**)canvas, (void*)hk_render, (void**)&orig_render);
            LOG("canvas hooked");
            load_mods();
            LOG("mods: %d", (int)mods.size());
        }
        busy = false;
    }
    return orig_invoke(m, obj, args, exc);
}

static void boot() {
    std::string base = "/sdcard/Android/data/" + package_name();
    mkdir(base.c_str(), 0770);
    mkdir((base + "/files").c_str(), 0770);
    logPath = base + "/files/ggloader.log";
    remove(logPath.c_str());
    LOG("GGLoader v3.0 started");
    void* h = nullptr;
    while (!(h = dlopen("libil2cpp.so", RTLD_NOLOAD | RTLD_NOW))) usleep(1000);
#define SYM(v, s) *(void**)&v = dlsym(h, s); if (!v) { LOG("missing %s", s); return; }
    SYM(domain_get, "il2cpp_domain_get")
    SYM(domain_get_assemblies, "il2cpp_domain_get_assemblies")
    SYM(assembly_get_image, "il2cpp_assembly_get_image")
    SYM(image_get_name, "il2cpp_image_get_name")
    SYM(class_from_name, "il2cpp_class_from_name")
    SYM(class_get_method, "il2cpp_class_get_method_from_name")
    SYM(runtime_invoke, "il2cpp_runtime_invoke")
    SYM(string_new, "il2cpp_string_new")
    SYM(resolve_icall, "il2cpp_resolve_icall")
    SYM(method_get_name, "il2cpp_method_get_name")
    SYM(object_new, "il2cpp_object_new")
    SYM(class_get_type, "il2cpp_class_get_type")
    SYM(type_get_object, "il2cpp_type_get_object")
    SYM(gchandle_new, "il2cpp_gchandle_new")
    SYM(class_get_methods, "il2cpp_class_get_methods")
    SYM(method_get_param_count, "il2cpp_method_get_param_count")
    SYM(method_get_param, "il2cpp_method_get_param")
    SYM(type_get_name, "il2cpp_type_get_name")
    SYM(string_chars, "il2cpp_string_chars")
    SYM(string_length, "il2cpp_string_length")
    *(void**)&array_new = dlsym(h, "il2cpp_array_new");   // необов'язковий: швидке створення текстур
    // Експорт може бути 4-байтним переходом (B): хук має стояти на справжній функції
    uint32_t* p = (uint32_t*)runtime_invoke;
    if ((*p & 0xFC000000) == 0x14000000) p += (int32_t)(*p << 6) >> 6;
    void* target = p;
    // моди кличуть оригінал напряму через трамплін
    A64HookFunction(target, (void*)hk_invoke, (void**)&orig_invoke);
    runtime_invoke = orig_invoke;
    LOG("hooked");
}

__attribute__((constructor)) static void start() { std::thread(boot).detach(); }
