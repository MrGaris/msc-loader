// GGLoader UI v3: меню модів на паузі гри: вкладки Mods / Settings / Log, анімації, FPS-лічильник.
// Поза паузою інтерфейс вимкнений і коштує один виклик Time.timeScale за кадр.
#pragma once
#include <cctype>
#include <chrono>
#include <cmath>
#include <functional>
#include <unordered_map>

struct Mod {
    std::string name, version, author, desc;
    void (*update)();
    bool enabled;
    bool locked = false;   // PC .dll-мод: показується, але ввімкнути не можна
};
static std::vector<Mod> mods;
static std::string modsPath;

// налаштування, які мод реєструє через ModApi (вкладка Settings)
struct ModSetting {
    std::string mod, key, title;
    std::vector<std::string> options;   // порожньо = перемикач 0/1
    int value = 0;
};
static std::vector<ModSetting> modSettings;

static void save_state();      // modloader.cpp: які моди вимкнені
static void save_settings();   // modloader.cpp: налаштування лоадера й модів (ggloader.cfg)

static void* (*object_new)(void*);
static void* (*resolve_icall)(const char*);
static void* (*class_get_type)(void*);
static void* (*type_get_object)(void*);
static uintptr_t (*gchandle_new)(void*, bool);
static void* (*array_new)(void*, uintptr_t);

namespace ui {

struct Config {
    bool anim = true, dim = true, fps = false, menuBtn = true;
    int corner = 0;   // 0 праворуч-вгорі, 1 ліворуч-вгорі, 2 праворуч-внизу, 3 ліворуч-внизу
    int size = 1;     // 0 малий, 1 середній, 2 великий
};
static Config cfg;

static const int PER_PAGE = 4;
static const char* VERSION = "3.0";

struct Rect { float x, y, w, h; };
struct Node {
    void *go = nullptr, *rt = nullptr, *img = nullptr, *cg = nullptr;
    float alpha = -1, x = -1e9f, y = -1e9f;
    bool on = true;
};
struct Row {
    Node card, track, knob, pill;
    void *stripe = nullptr, *head = nullptr, *sub = nullptr, *pillText = nullptr;
    float tog = 0, y = 0;
    Rect hit{};
};
// один пункт списку: або перемикач (kind 0), або значення, що перебирається тапом (kind 1), або просто інфо (kind 2)
struct Item {
    std::string head, sub, value;
    int kind = 0;
    bool on = false, locked = false;
    std::function<void()> tap;
};

// ---------- палітра ----------
static const unsigned C_PANEL = 0x12151CF8, C_CARD = 0x1B202BFF, C_ACCENT = 0x2DD4BFFF,
    C_TEXT = 0xF1F4F9FF, C_DIM = 0x8E97AAFF, C_BTN = 0x262B38FF, C_INK = 0x0B1014FF,
    C_TRACK_OFF = 0x373E4DFF, C_TRACK_ON = 0x14B8A6FF, C_KNOB_OFF = 0x9AA3B5FF, C_KNOB_ON = 0xFFFFFFFF,
    C_STRIPE_OFF = 0x373E4DFF, C_STRIPE_ON = 0x2DD4BFFF, C_STRIPE_VAL = 0x2DD4BF66, C_PILL = 0x2DD4BF2E,
    C_LOG = 0x0D1016FF;

// ---------- стан ----------
static bool failed, ready, paused, isOpen, noPauseInfo, roundOk, spriteOk, needRebuild;
static float s = 1, W, H;
static int tab, pageOf[3];
static float btnT, panT, rowsT = 99;

static void *font, *roundTex;
static void *kGO, *kTransform, *kRect, *kImage, *kText, *kGraphic, *kCG;
static const void *mPos, *mSize, *mAnchMin, *mAnchMax, *mPivot, *mColor, *mActive, *mText, *mAlpha,
    *mSprite, *mType;
static void (*fAlpha)(void*, float);
static float (*fTimeScale)();
static bool (*fMouseDown)(int);
static const void *mTimeScale, *mMouseDown, *mMousePos;

static Node root, dim, btn, panelRoot, pager, emptyBox, logCard, logFooter, fpsBox;
static Node tabBg[3];
static Row rows[PER_PAGE];
static void *subTitle, *pageText, *fpsText, *logText, *tabText[3];
static Rect btnHit, panelHit, closeHit, prevHit, nextHit, tabHit[3], logHit;
static float btnX, btnY, bw, bh, pw, ph, panX, panY, slideX, slideY;
static unsigned lastDim = 0xFFFF;
static std::vector<Item> items;

// ---------- il2cpp: класи й методи (усе кешується) ----------
static void* image(const char* dll) {
    static std::unordered_map<std::string, void*> imgs;
    if (imgs.empty()) {
        size_t n = 0;
        const void** list = domain_get_assemblies(domain_get(), &n);
        for (size_t i = 0; i < n; i++) {
            void* img = assembly_get_image(list[i]);
            imgs[image_get_name(img)] = img;
        }
    }
    auto it = imgs.find(dll);
    return it == imgs.end() ? nullptr : it->second;
}
static void* klass(const char* dll, const char* ns, const char* name) {
    void* img = image(dll);
    return img ? class_from_name(img, ns, name) : nullptr;
}
static void* core(const char* n) { return klass("UnityEngine.CoreModule.dll", "UnityEngine", n); }
static void* uik(const char* n) { return klass("UnityEngine.UI.dll", "UnityEngine.UI", n); }
static const void* meth(void* k, const char* name, int argc) { return k ? class_get_method(k, name, argc) : nullptr; }

// обов'язковий виклик: якщо методу немає, інтерфейс вимикається
static void* call(void* k, const char* name, int argc, void* obj, void** args = nullptr) {
    const void* m = meth(k, name, argc);
    if (!m) { LOG("ui: missing %s", name); failed = true; return nullptr; }
    return invoke(m, obj, args);
}
// необов'язковий: просто повертає nullptr
static void* soft(void* k, const char* name, int argc, void* obj, void** args = nullptr) {
    const void* m = meth(k, name, argc);
    return m ? invoke(m, obj, args) : nullptr;
}
template <class T> static T value(void* boxed) { return boxed ? *(T*)((char*)boxed + 16) : T(); }
static void* keep(void* o) { if (o) gchandle_new(o, false); return o; }
static void* typeOf(void* k) { return k ? type_get_object(class_get_type(k)) : nullptr; }

static void set(void* k, const char* name, void* obj, void* arg) { void* a[] = { arg }; call(k, name, 1, obj, a); }
static void setInt(void* k, const char* name, void* obj, int v) { set(k, name, obj, &v); }
static void vec2(const void* m, void* rt, float x, float y) { float v[2] = { x, y }; void* a[] = { v }; invoke(m, rt, a); }

// UnityEngine.Object.op_Implicit: false, якщо об'єкт знищений (наприклад, після зміни сцени)
static bool objAlive(void* o) {
    static const void* m = meth(core("Object"), "op_Implicit", 1);
    if (!m || !o) return false;
    void* a[] = { o };
    return value<bool>(invoke(m, nullptr, a));
}

// ---------- анімація ----------
static float clamp01(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static float easeOut(float t) { t = 1 - clamp01(t); return 1 - t * t * t; }
static float easeBack(float t) { t = clamp01(t) - 1; const float c = 1.70158f; return 1 + (c + 1) * t * t * t + c * t * t; }
static float easeInOut(float t) { t = clamp01(t); return t * t * (3 - 2 * t); }
static float approach(float v, float goal, float step) { return v < goal ? fminf(goal, v + step) : fmaxf(goal, v - step); }
static unsigned mix(unsigned a, unsigned b, float t) {
    unsigned out = 0;
    for (int sh = 24; sh >= 0; sh -= 8) {
        float ca = (a >> sh) & 255, cb = (b >> sh) & 255;
        out |= (unsigned)(ca + (cb - ca) * t + 0.5f) << sh;
    }
    return out;
}

// ---------- примітиви ----------
static void paint(void* graphic, unsigned rgba) {
    float c[4] = { (rgba >> 24) / 255.f, ((rgba >> 16) & 255) / 255.f, ((rgba >> 8) & 255) / 255.f, (rgba & 255) / 255.f };
    void* a[] = { c };
    invoke(mColor, graphic, a);
}
static void setText(void* text, const std::string& v) { void* a[] = { string_new(v.c_str()) }; invoke(mText, text, a); }
static void setActive(Node& n, bool v) {
    if (!n.go || n.on == v) return;
    n.on = v;
    void* a[] = { &v };
    invoke(mActive, n.go, a);
}
static void setPos(Node& n, float x, float y) {
    if (fabsf(n.x - x) < 0.25f && fabsf(n.y - y) < 0.25f) return;
    n.x = x; n.y = y;
    vec2(mPos, n.rt, x, y);
}
static void setAlpha(Node& n, float a) {
    if (!n.cg) return;
    a = clamp01(a);
    if (fabsf(a - n.alpha) < 0.004f) return;
    n.alpha = a;
    if (fAlpha) fAlpha(n.cg, a);
    else if (mAlpha) { void* v[] = { &a }; invoke(mAlpha, n.cg, v); }
}

static void* gameObject(const char* name) {
    if (!kGO) { failed = true; return nullptr; }
    void* go = keep(object_new(kGO));
    set(kGO, ".ctor", go, string_new(name));
    return go;
}
static void* addTo(void* go, void* k, bool must = true) {
    if (!k) { if (must) failed = true; return nullptr; }
    void* a[] = { typeOf(k) };
    return keep(must ? call(kGO, "AddComponent", 1, go, a) : soft(kGO, "AddComponent", 1, go, a));
}
static void attach(Node& n, Node& parent, Rect r) {
    n.rt = call(kGO, "get_transform", 0, n.go);
    bool stay = false;
    void* a[] = { parent.rt, &stay };
    call(kTransform, "SetParent", 2, n.rt, a);
    vec2(mAnchMin, n.rt, 0, 0);
    vec2(mAnchMax, n.rt, 0, 0);
    vec2(mPivot, n.rt, 0, 0);
    vec2(mSize, n.rt, r.w, r.h);
    vec2(mPos, n.rt, r.x, r.y);
    n.x = r.x; n.y = r.y;
}

// ---------- заокруглені кути ----------
// Одна велика текстура 9-slice (радіус 128 px, з mip-рівнями): малі радіуси виходять зі стиснення, а не з
// розтягування, тому краї гладкі. Різні радіуси на екрані задаються через pixelsPerUnit спрайта.
static const int TR = 128;
static std::unordered_map<int, void*> sprites;

static void* makeTexture() {
    void* kT = core("Texture2D");
    const void* ctor = meth(kT, ".ctor", 2);
    if (!ctor) return nullptr;
    const int T = TR * 2 + 4;
    std::vector<uint8_t> px(T * T * 4, 255);
    const int SS = 3;   // суперсемплінг 3x3 для м'якого краю
    for (int y = 0; y < T; y++)
        for (int x = 0; x < T; x++) {
            float cov = 0;
            for (int j = 0; j < SS; j++)
                for (int i = 0; i < SS; i++) {
                    float fx = x + (i + .5f) / SS, fy = y + (j + .5f) / SS;
                    float dx = fmaxf(fmaxf(TR - fx, fx - (T - TR)), 0.f), dy = fmaxf(fmaxf(TR - fy, fy - (T - TR)), 0.f);
                    cov += sqrtf(dx * dx + dy * dy) <= TR ? 1.f : 0.f;
                }
            px[(y * T + x) * 4 + 3] = (uint8_t)(cov / (SS * SS) * 255.f + .5f);
        }
    void* tex = keep(object_new(kT));
    int w = T, h = T;
    void* ca[] = { &w, &h };
    invoke(ctor, tex, ca);
    bool filled = false;
    void* k32 = core("Color32");
    const void* set32 = meth(kT, "SetPixels32", 1);
    if (array_new && k32 && set32) {
        void* arr = array_new(k32, T * T);
        if (arr) {
            memcpy((char*)arr + 32, px.data(), px.size());
            void* a[] = { arr };
            invoke(set32, tex, a);
            filled = true;
        }
    }
    if (!filled) {   // запасний (повільний) шлях
        const void* setPx = meth(kT, "SetPixel", 3);
        if (!setPx) return nullptr;
        for (int y = 0; y < T; y++)
            for (int x = 0; x < T; x++) {
                float c[4] = { 1, 1, 1, px[(y * T + x) * 4 + 3] / 255.f };
                void* a[] = { &x, &y, c };
                invoke(setPx, tex, a);
            }
    }
    if (const void* ap = meth(kT, "Apply", 0)) invoke(ap, tex, nullptr);   // Apply() будує й mip-рівні
    else {
        bool t = true, f = false;
        void* a[] = { &t, &f };
        soft(kT, "Apply", 2, tex, a);
    }
    int clampMode = 1;
    void* wa[] = { &clampMode };
    soft(core("Texture"), "set_wrapMode", 1, tex, wa);
    return tex;
}

static void* sprite(float r) {
    int key = (int)lrintf(r);
    if (key < 2 || !roundTex) return nullptr;
    auto it = sprites.find(key);
    if (it != sprites.end()) return it->second;
    const int T = TR * 2 + 4;
    float rect[4] = { 0, 0, (float)T, (float)T }, pivot[2] = { .5f, .5f };
    float ppu = 100.f * TR / key, border[4] = { (float)TR, (float)TR, (float)TR, (float)TR };
    unsigned extrude = 0;
    int meshType = 0;   // FullRect
    void* a[] = { roundTex, rect, pivot, &ppu, &extrude, &meshType, border };
    void* sp = keep(soft(core("Sprite"), "Create", 7, nullptr, a));
    if (sp) spriteOk = true;
    sprites[key] = sp;
    return sp;
}
static void rounded(void* img, float r) {
    if (!roundOk) return;
    void* sp = sprite(r);
    if (!sp) return;
    int sliced = 1;
    void* a1[] = { sp };
    void* a2[] = { &sliced };
    invoke(mSprite, img, a1);
    invoke(mType, img, a2);
}

static Node box(Node& parent, Rect r, unsigned color, float radius = 0) {
    Node n;
    n.go = gameObject("b");
    n.img = addTo(n.go, kImage);
    attach(n, parent, r);
    paint(n.img, color);
    if (radius > 0) rounded(n.img, radius);
    return n;
}
static void* label(Node& parent, Rect r, const std::string& v, int size, int align, unsigned color = C_TEXT) {
    Node n;
    n.go = gameObject("t");
    void* t = addTo(n.go, kText);
    attach(n, parent, r);
    set(kText, "set_font", t, font);
    setInt(kText, "set_fontSize", t, (int)(size * s));
    setInt(kText, "set_alignment", t, align);
    bool off = false;
    void* a[] = { &off };
    soft(kGraphic, "set_raycastTarget", 1, t, a);   // підписи не перехоплюють дотики
    paint(t, color);
    setText(t, v);
    return t;
}

static void* find_font() {
    void* k = klass("UnityEngine.TextRenderingModule.dll", "UnityEngine", "Font");
    void* a[] = { typeOf(k), string_new("LegacyRuntime.ttf") };
    void* f = call(core("Resources"), "GetBuiltinResource", 2, nullptr, a);
    if (f) return keep(f);
    // запасний варіант: будь-який шрифт, який уже є в грі
    void* b[] = { typeOf(k) };
    void* arr = call(core("Resources"), "FindObjectsOfTypeAll", 1, nullptr, b);
    if (!arr || !*(size_t*)((char*)arr + 24)) return nullptr;
    failed = false;
    return keep(*(void**)((char*)arr + 32));
}

// ---------- розкладка (залежить від розміру екрана, кута кнопки й масштабу) ----------
static const float KSCALE[3] = { 0.85f, 1.0f, 1.1f };
static void layout() {
    s = H / 720.f * KSCALE[cfg.size];
    float m = 28 * s;
    bool right = cfg.corner == 0 || cfg.corner == 2, top = cfg.corner < 2;
    bw = 150 * s; bh = 46 * s;
    btnX = right ? W - m - bw : m;
    btnY = top ? H - m - bh : m;
    pw = 580 * s; ph = 560 * s;
    panX = right ? W - m - pw : m;
    panY = top ? btnY - 12 * s - ph : btnY + bh + 12 * s;
    slideX = right ? 70 * s : -70 * s;
    slideY = top ? 26 * s : -26 * s;
}

static void screenSize(int& w, int& h) {
    static bool init;
    static int (*fw)(), (*fh)();
    if (!init) {
        init = true;
        fw = (int (*)())resolve_icall("UnityEngine.Screen::get_width()");
        fh = (int (*)())resolve_icall("UnityEngine.Screen::get_height()");
    }
    if (fw && fh) { w = fw(); h = fh(); return; }
    void* k = core("Screen");
    w = value<int>(call(k, "get_width", 0, nullptr));
    h = value<int>(call(k, "get_height", 0, nullptr));
}

// ---------- вміст вкладок ----------
static const char* TAB_NAMES[3] = { "Mods", "Settings", "Log" };
static const char* CORNER_NAMES[4] = { "Top right", "Top left", "Bottom right", "Bottom left" };
static const char* SIZE_NAMES[3] = { "Small", "Medium", "Large" };

static std::string esc(const std::string& v) {   // '<' ламає rich text
    std::string o;
    for (char c : v) o += c == '<' ? std::string("\xE2\x80\xB9") : std::string(1, c);
    return o;
}

static std::string readLog() {
    FILE* f = fopen(logPath.c_str(), "r");
    if (!f) return "<color=#8E97AA>No log file yet</color>";
    fseek(f, 0, SEEK_END);
    long n = ftell(f), from = n > 9000 ? n - 9000 : 0;
    fseek(f, from, SEEK_SET);
    std::string buf((size_t)(n - from), 0);
    buf.resize(fread(&buf[0], 1, buf.size(), f));
    fclose(f);
    std::vector<std::string> lines;
    for (size_t st = 0; st < buf.size();) {
        size_t e = buf.find('\n', st);
        if (e == std::string::npos) e = buf.size();
        lines.push_back(buf.substr(st, e - st));
        st = e + 1;
    }
    if (from > 0 && !lines.empty()) lines.erase(lines.begin());   // перший рядок міг обрізатись
    std::string out;
    for (size_t i = lines.size() > 22 ? lines.size() - 22 : 0; i < lines.size(); i++) {
        std::string l = lines[i], low = l;
        for (auto& c : low) c = (char)tolower((unsigned char)c);
        if (l.size() > 78) {
            size_t cut = 77;
            while (cut > 0 && ((unsigned char)l[cut] & 0xC0) == 0x80) cut--;
            l = l.substr(0, cut) + "...";
        }
        const char* col = "#B4BCCB";
        if (low.find("fail") != std::string::npos || low.find("missing") != std::string::npos ||
            low.find("exception") != std::string::npos || low.find("error") != std::string::npos) col = "#F87171";
        else if (low.find("loaded") != std::string::npos || low.find("ready") != std::string::npos ||
                 low.find("built") != std::string::npos) col = "#5EEAD4";
        out += std::string("<color=") + col + ">" + esc(l) + "</color>\n";
    }
    return out;
}

static void buildItems() {
    items.clear();
    if (tab == 0) {
        for (size_t i = 0; i < mods.size(); i++) {
            Mod& m = mods[i];
            Item it;
            it.kind = 0; it.on = m.enabled; it.locked = m.locked;
            it.head = "<b>" + esc(m.name) + "</b>";
            if (m.locked) it.head += "  <color=#F59E0B>PC</color>";
            else if (!m.version.empty())
                it.head += "  <color=#5EEAD4>" + std::string(isdigit((unsigned char)m.version[0]) ? "v" : "") + esc(m.version) + "</color>";
            if (!m.author.empty()) it.sub += "<color=#8E97AA>by " + esc(m.author) + "</color>\n";
            it.sub += "<color=#B4BCCB>" + esc(m.desc) + "</color>";
            it.tap = [i] {
                if (mods[i].locked) return;
                mods[i].enabled = !mods[i].enabled;
                save_state();
            };
            items.push_back(it);
        }
    } else if (tab == 1) {
        auto addToggle = [](const char* head, const char* sub, bool* flag) {
            Item it;
            it.kind = 0; it.on = *flag;
            it.head = std::string("<b>") + head + "</b>";
            it.sub = std::string("<color=#8E97AA>") + sub + "</color>";
            it.tap = [flag] { *flag = !*flag; save_settings(); };
            items.push_back(it);
        };
        addToggle("Animations", "Smooth transitions and effects", &cfg.anim);
        addToggle("Dim background", "Darken the game behind the menu", &cfg.dim);
        addToggle("FPS counter", "Show frames per second in the corner", &cfg.fps);
        addToggle("Button in main menu", "Show Mods button before the game starts", &cfg.menuBtn);
        Item pos;
        pos.kind = 1; pos.value = CORNER_NAMES[cfg.corner];
        pos.head = "<b>Button position</b>";
        pos.sub = "<color=#8E97AA>Tap to move the Mods button</color>";
        pos.tap = [] { cfg.corner = (cfg.corner + 1) % 4; save_settings(); needRebuild = true; };
        items.push_back(pos);
        Item sz;
        sz.kind = 1; sz.value = SIZE_NAMES[cfg.size];
        sz.head = "<b>Interface size</b>";
        sz.sub = "<color=#8E97AA>Tap to change the menu scale</color>";
        sz.tap = [] { cfg.size = (cfg.size + 1) % 3; save_settings(); needRebuild = true; };
        items.push_back(sz);
        for (size_t j = 0; j < modSettings.size(); j++) {   // налаштування, які зареєстрували моди
            ModSetting& ms = modSettings[j];
            Item it;
            it.head = "<b>" + esc(ms.title) + "</b>";
            it.sub = "<color=#8E97AA>" + esc(ms.mod) + "</color>";
            if (ms.options.empty()) {
                it.kind = 0; it.on = ms.value != 0;
                it.tap = [j] { modSettings[j].value = !modSettings[j].value; save_settings(); };
            } else {
                it.kind = 1; it.value = ms.options[(size_t)ms.value % ms.options.size()];
                it.tap = [j] {
                    ModSetting& m = modSettings[j];
                    m.value = (m.value + 1) % (int)m.options.size();
                    save_settings();
                };
            }
            items.push_back(it);
        }
        Item info;
        info.kind = 2;
        info.head = std::string("<b>GGLoader</b>  <color=#5EEAD4>v") + VERSION + "</color>";
        info.sub = "<color=#8E97AA>Mods folder:</color>\n<color=#B4BCCB>" + esc(modsPath) + "</color>";
        items.push_back(info);
    }
}

static int pageCount() { return items.empty() ? 1 : ((int)items.size() + PER_PAGE - 1) / PER_PAGE; }

static void applyToggle(Row& r) {
    float e = easeInOut(r.tog);
    paint(r.track.img, mix(C_TRACK_OFF, C_TRACK_ON, e));
    paint(r.knob.img, mix(C_KNOB_OFF, C_KNOB_ON, e));
    paint(r.stripe, mix(C_STRIPE_OFF, C_STRIPE_ON, e));
    setPos(r.knob, (4 + 30 * e) * s, 4 * s);
}
static void applyFps() { setActive(fpsBox, cfg.fps); }

// оновлює весь вміст панелі; snap = без анімації перемикачів
static void refresh(bool snap) {
    buildItems();
    int pages = pageCount();
    int& page = pageOf[tab];
    page = ((page % pages) + pages) % pages;

    for (int i = 0; i < 3; i++) {   // вкладки
        bool on = i == tab;
        paint(tabBg[i].img, on ? C_ACCENT : C_CARD);
        paint(tabText[i], on ? C_INK : C_DIM);
    }
    if (tab == 0) {
        int act = 0;
        for (auto& m : mods) if (m.enabled) act++;
        setText(subTitle, std::to_string(mods.size()) + " installed  \xC2\xB7  " + std::to_string(act) + " active");
    } else if (tab == 1) setText(subTitle, "Loader and mod options");
    else setText(subTitle, "Latest lines of ggloader.log");

    for (int i = 0; i < PER_PAGE; i++) {
        size_t n = (size_t)page * PER_PAGE + i;
        Row& r = rows[i];
        bool vis = tab != 2 && n < items.size();
        setActive(r.card, vis);
        if (!vis) continue;
        Item& it = items[n];
        setText(r.head, it.head);
        setText(r.sub, it.sub);
        setActive(r.track, it.kind == 0);
        setActive(r.pill, it.kind == 1);
        if (it.kind == 1) { setText(r.pillText, it.value); paint(r.stripe, C_STRIPE_VAL); }
        if (it.kind == 2) paint(r.stripe, C_STRIPE_OFF);
        if (it.kind == 0 && snap) { r.tog = it.on ? 1.f : 0.f; applyToggle(r); }
    }
    setText(pageText, std::to_string(page + 1) + " / " + std::to_string(pages));
    setActive(pager, tab != 2 && pages > 1);
    setActive(emptyBox, tab == 0 && mods.empty());
    setActive(logCard, tab == 2);
    setActive(logFooter, tab == 2);
    if (tab == 2) setText(logText, readLog());
    applyFps();
}

// ---------- застосування стану анімації до об'єктів ----------
static void applyBtn() {
    setPos(btn, btnX + (1 - easeBack(btnT)) * slideX, btnY);
    setAlpha(btn, easeOut(btnT));
}
static void applyPanel() {
    float e = easeOut(panT);
    setPos(panelRoot, panX, panY + (1 - e) * slideY);
    setAlpha(panelRoot, e);
    unsigned d = cfg.dim ? (unsigned)(e * 125.f) : 0;
    if (d != lastDim) { lastDim = d; paint(dim.img, d); }
}
static void applyRows() {
    for (int i = 0; i < PER_PAGE; i++) {
        float a = easeOut((rowsT - 0.10f - i * 0.055f) / 0.30f);
        setPos(rows[i].card, 16 * s + (1 - a) * 34 * s, rows[i].y);
        setAlpha(rows[i].card, a);
    }
}

// ---------- побудова ----------
static void build() {
    kGO = core("GameObject"); kTransform = core("Transform"); kRect = core("RectTransform");
    kImage = uik("Image"); kText = uik("Text"); kGraphic = uik("Graphic");
    kCG = klass("UnityEngine.UIModule.dll", "UnityEngine", "CanvasGroup");
    mPos = meth(kRect, "set_anchoredPosition", 1); mSize = meth(kRect, "set_sizeDelta", 1);
    mAnchMin = meth(kRect, "set_anchorMin", 1); mAnchMax = meth(kRect, "set_anchorMax", 1);
    mPivot = meth(kRect, "set_pivot", 1);
    mColor = meth(kGraphic, "set_color", 1); mActive = meth(kGO, "SetActive", 1);
    mText = meth(kText, "set_text", 1);
    mSprite = meth(kImage, "set_sprite", 1); mType = meth(kImage, "set_type", 1);
    mAlpha = meth(kCG, "set_alpha", 1);
    fAlpha = (void (*)(void*, float))resolve_icall("UnityEngine.CanvasGroup::set_alpha(System.Single)");
    if (!kGO || !kTransform || !kRect || !kImage || !kText || !kGraphic || !mPos || !mSize || !mAnchMin ||
        !mAnchMax || !mPivot || !mColor || !mActive || !mText) {
        LOG("ui: missing core classes or methods");
        failed = true;
        return;
    }
    int sw = 0, sh = 0;
    screenSize(sw, sh);
    W = (float)sw; H = (float)sh;
    layout();
    if (!font) font = find_font();
    if (!font) { LOG("ui: no font"); failed = true; return; }
    if (!roundTex && !roundOk) {   // текстуру кутів робимо один раз на запуск
        roundOk = mSprite && mType;
        if (roundOk) roundTex = makeTexture();
        roundOk = roundOk && roundTex;
    }
    lastDim = 0xFFFF;

    // кореневий Canvas
    root = Node();
    root.go = gameObject("GGLoaderUI");
    void* canvas = klass("UnityEngine.UIModule.dll", "UnityEngine", "Canvas");
    void* c = addTo(root.go, canvas);
    // Canvas.set_renderMode вирізаний з C#-коду гри, тому кличемо функцію рушія напряму
    auto setRenderMode = (void (*)(void*, int))resolve_icall("UnityEngine.Canvas::set_renderMode(UnityEngine.RenderMode)");
    if (setRenderMode) setRenderMode(c, 0);  // ScreenSpaceOverlay
    root.rt = call(kGO, "get_transform", 0, root.go);
    setInt(canvas, "set_sortingOrder", c, 30000);
    addTo(root.go, uik("GraphicRaycaster"), false);   // дотики по меню не проходять у гру
    set(core("Object"), "DontDestroyOnLoad", nullptr, root.go);

    const float R = 22 * s;
    dim = box(root, { 0, 0, W, H }, 0x00000000);   // затемнення за панеллю

    // ---- кнопка Mods ----
    btn = box(root, { btnX, btnY, bw, bh }, 0x00000000);
    btn.cg = addTo(btn.go, kCG, false);
    box(btn, { 0, 0, bw, bh }, C_ACCENT, bh / 2);
    box(btn, { 2.5f * s, 2.5f * s, bw - 5 * s, bh - 5 * s }, 0x10131AF6, (bh - 5 * s) / 2);
    for (int i = 0; i < 4; i++) {   // іконка 2x2
        float gx = 20 * s + (i % 2) * 10 * s, gy = (bh - 17 * s) / 2 + (i / 2) * 10 * s;
        box(btn, { gx, gy, 7 * s, 7 * s }, i == 3 ? 0x2DD4BF88 : C_ACCENT, 2 * s);
    }
    label(btn, { 46 * s, 0, 64 * s, bh }, "<b>Mods</b>", 19, 3);
    float bd = 24 * s;
    box(btn, { bw - 14 * s - bd, (bh - bd) / 2, bd, bd }, C_ACCENT, bd / 2);
    label(btn, { bw - 14 * s - bd, (bh - bd) / 2, bd, bd }, "<b>" + std::to_string(mods.size()) + "</b>", 14, 4, C_INK);
    btnHit = { btnX - 8 * s, btnY - 8 * s, bw + 16 * s, bh + 16 * s };

    // ---- панель ----
    panelHit = { panX, panY, pw, ph };
    panelRoot = box(root, { panX, panY, pw, ph }, 0x00000000);
    panelRoot.cg = addTo(panelRoot.go, kCG, false);
    const float sp[3] = { 4, 10, 18 };
    const unsigned shadowC[3] = { 0x00000028, 0x0000001A, 0x00000010 };
    for (int i = 0; i < 3; i++)   // м'яка тінь з трьох шарів
        box(panelRoot, { -sp[i] * s, (-sp[i] - 8) * s, pw + 2 * sp[i] * s, ph + 2 * sp[i] * s }, shadowC[i], R + sp[i] * s);
    box(panelRoot, { -1.5f * s, -1.5f * s, pw + 3 * s, ph + 3 * s }, 0xFFFFFF1E, R + 1.5f * s);
    box(panelRoot, { 0, 0, pw, ph }, C_PANEL, R);

    // шапка
    float hy = ph - 37 * s;
    for (int i = 0; i < 4; i++)
        box(panelRoot, { (22 + (i % 2) * 15) * s, hy - 13 * s + (i / 2) * 15 * s, 11 * s, 11 * s }, i == 3 ? 0x2DD4BF88 : C_ACCENT, 3 * s);
    label(panelRoot, { 64 * s, hy - 2 * s, 320 * s, 32 * s }, "<b>GGLoader</b>", 22, 3);
    subTitle = label(panelRoot, { 64 * s, hy - 26 * s, 320 * s, 22 * s }, "", 13, 3, C_DIM);
    float cb = 36 * s;
    Rect cr = { pw - 22 * s - cb, hy - cb / 2, cb, cb };
    Node closeBtn = box(panelRoot, cr, C_BTN, cb / 2);
    label(closeBtn, { 0, 0, cb, cb * 1.05f }, "\xC3\x97", 26, 4);
    closeHit = { panX + cr.x - 10 * s, panY + cr.y - 10 * s, cb + 20 * s, cb + 20 * s };
    box(panelRoot, { 20 * s, 483 * s, pw - 40 * s, 1.5f * s }, 0xFFFFFF14);

    // вкладки
    float tw = (pw - 48 * s) / 3;
    for (int i = 0; i < 3; i++) {
        Rect tr = { 16 * s + i * (tw + 8 * s), 438 * s, tw, 38 * s };
        tabBg[i] = box(panelRoot, tr, C_CARD, 19 * s);
        tabText[i] = label(tabBg[i], { 0, 0, tw, 38 * s * 1.04f }, std::string("<b>") + TAB_NAMES[i] + "</b>", 15, 4, C_DIM);
        tabHit[i] = { panX + tr.x, panY + tr.y - 4 * s, tr.w, tr.h + 8 * s };
    }

    // рядки списку
    for (int i = 0; i < PER_PAGE; i++) {
        Row& r = rows[i];
        r = Row();
        float rw = pw - 32 * s, rh = 82 * s;
        Rect rr = { 16 * s, (68 + (3 - i) * 92) * s, rw, rh };
        r.y = rr.y;
        r.card = box(panelRoot, rr, C_CARD, 14 * s);
        r.card.cg = addTo(r.card.go, kCG, false);
        r.stripe = box(r.card, { 10 * s, 22 * s, 4 * s, rh - 44 * s }, C_STRIPE_OFF, 2 * s).img;
        r.head = label(r.card, { 26 * s, 44 * s, rw - 26 * s - 118 * s, 30 * s }, "", 19, 3);
        r.sub = label(r.card, { 26 * s, 6 * s, rw - 26 * s - 118 * s, 40 * s }, "", 14, 0);
        float tgw = 62 * s, tgh = 34 * s;
        r.track = box(r.card, { rw - 16 * s - tgw, (rh - tgh) / 2, tgw, tgh }, C_TRACK_OFF, tgh / 2);
        r.knob = box(r.track, { 4 * s, 4 * s, 26 * s, 26 * s }, C_KNOB_OFF, 13 * s);
        float plw = 104 * s, plh = 34 * s;
        r.pill = box(r.card, { rw - 14 * s - plw, (rh - plh) / 2, plw, plh }, C_PILL, plh / 2);
        r.pillText = label(r.pill, { 0, 0, plw, plh * 1.04f }, "", 13, 4, 0x5EEAD4FF);
        r.hit = { panX + rr.x, panY + rr.y, rr.w, rr.h };
    }

    // перемикач сторінок
    pager = box(panelRoot, { 0, 0, pw, 62 * s }, 0x00000000);
    Rect pr = { pw / 2 - 132 * s, 10 * s, 64 * s, 44 * s }, nr = { pw / 2 + 68 * s, 10 * s, 64 * s, 44 * s };
    Node pb = box(pager, pr, C_CARD, 14 * s), nb = box(pager, nr, C_CARD, 14 * s);
    label(pb, { 0, 0, pr.w, pr.h * 1.05f }, "\xE2\x80\xB9", 30, 4);
    label(nb, { 0, 0, nr.w, nr.h * 1.05f }, "\xE2\x80\xBA", 30, 4);
    pageText = label(pager, { pw / 2 - 60 * s, 10 * s, 120 * s, 44 * s }, "", 17, 4, C_DIM);
    prevHit = { panX + pr.x, panY + pr.y - 6 * s, pr.w, pr.h + 12 * s };
    nextHit = { panX + nr.x, panY + nr.y - 6 * s, nr.w, nr.h + 12 * s };

    // порожній список
    emptyBox = box(panelRoot, { 0, 68 * s, pw, 358 * s }, 0x00000000);
    label(emptyBox, { 0, 0, pw, 358 * s }, "<b>No mods installed</b>\n<color=#8E97AA><size=" + std::to_string((int)(15 * s)) +
          ">Drop .so mods into the mods folder</size></color>", 20, 4);

    // вкладка Log
    logCard = box(panelRoot, { 16 * s, 68 * s, pw - 32 * s, 358 * s }, C_LOG, 14 * s);
    logText = label(logCard, { 12 * s, 8 * s, pw - 32 * s - 24 * s, 358 * s - 16 * s }, "", 11, 0);
    logHit = { panX + 16 * s, panY + 68 * s, pw - 32 * s, 358 * s };
    logFooter = box(panelRoot, { 0, 0, pw, 62 * s }, 0x00000000);
    label(logFooter, { 0, 10 * s, pw, 44 * s }, "Tap the log to refresh", 14, 4, C_DIM);

    // FPS-лічильник: з протилежного від кнопки боку
    {
        float m = 28 * s, fw = 96 * s, fh = 32 * s;
        bool right = cfg.corner == 0 || cfg.corner == 2, top = cfg.corner < 2;
        fpsBox = box(root, { right ? m : W - m - fw, top ? H - m - fh : m, fw, fh }, 0x0B0E14C0, 10 * s);
        fpsText = label(fpsBox, { 0, 0, fw, fh * 1.04f }, "", 15, 4);
    }

    refresh(true);

    // початковий стан: усе сховано, кнопка чекає на анімацію появи
    setActive(dim, false);
    setActive(panelRoot, false);
    btnT = panT = 0;
    setAlpha(btn, 0);
    setPos(btn, btnX + slideX, btnY);
    LOG("ui: built %dx%d, scale %.2f, rounded corners %s", (int)W, (int)H, s, spriteOk ? "on" : "off (flat)");
}

// ---------- пауза, головне меню, введення ----------
static bool inside(const Rect& r, float x, float y) { return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h; }
static float lastTs = 1;

static void initHooks() {
    fTimeScale = (float (*)())resolve_icall("UnityEngine.Time::get_timeScale()");
    if (!fTimeScale) mTimeScale = meth(core("Time"), "get_timeScale", 0);
    fMouseDown = (bool (*)(int))resolve_icall("UnityEngine.Input::GetMouseButtonDown(System.Int32)");
    void* in = klass("UnityEngine.InputLegacyModule.dll", "UnityEngine", "Input");
    if (!fMouseDown) mMouseDown = meth(in, "GetMouseButtonDown", 1);
    mMousePos = meth(in, "get_mousePosition", 0);
    noPauseInfo = !fTimeScale && !mTimeScale;
    LOG("ui: pause detect %s, input %s", noPauseInfo ? "UNAVAILABLE (menu always visible)" : (fTimeScale ? "icall" : "managed"),
        fMouseDown ? "icall" : (mMouseDown ? "managed" : "NONE"));
}

// Головне меню = у сцені ще немає об'єкта PLAYER. Знайдений гравець кешується, тому дорогий
// GameObject.Find виконується лише в меню (раз на 15 кадрів), а в грі це дешева перевірка "живий чи ні".
static bool inMainMenu() {
    static bool init, cached;
    static int frame, lastLog = -1;
    static const void* mFind;
    static void *player, *sPlayer;
    if (!init) {
        init = true;
        mFind = meth(core("GameObject"), "Find", 1);
        sPlayer = keep(string_new("PLAYER"));
        LOG("ui: main menu detect %s", mFind ? "on" : "off");
    }
    if (!mFind) return false;
    if (frame++ % 15) return cached;
    if (player && objAlive(player)) return cached = false;
    player = nullptr;
    void* a[] = { sPlayer };
    player = keep(invoke(mFind, nullptr, a));
    cached = player == nullptr;
    if (lastLog != (int)cached) { lastLog = cached; LOG("ui: %s", cached ? "main menu" : "in game"); }
    return cached;
}

static bool isPaused() {
    if (inMainMenu()) return cfg.menuBtn;   // у головному меню кнопку можна вимкнути в Settings
    if (noPauseInfo) return true;
    lastTs = fTimeScale ? fTimeScale() : value<float>(invoke(mTimeScale, nullptr, nullptr));
    return lastTs < 0.001f;
}
static bool mouseDown() {
    if (fMouseDown) return fMouseDown(0);
    if (!mMouseDown) return false;
    int b = 0;
    void* a[] = { &b };
    return value<bool>(invoke(mMouseDown, nullptr, a));
}

static void restartRows() { rowsT = cfg.anim ? 0.f : 9.f; }
static void openPanel(bool v) {
    isOpen = v;
    if (v) { restartRows(); refresh(true); }   // свіжі дані (лог, стан модів) щоразу при відкритті
}

static void handleTap() {
    struct V3 { float x, y, z; };
    V3 p = value<V3>(invoke(mMousePos, nullptr, nullptr));
    if (btnT > 0.5f && inside(btnHit, p.x, p.y)) { openPanel(!isOpen); return; }
    if (!isOpen) return;
    if (!inside(panelHit, p.x, p.y) || inside(closeHit, p.x, p.y)) { openPanel(false); return; }
    for (int i = 0; i < 3; i++)
        if (inside(tabHit[i], p.x, p.y)) {
            if (i != tab) { tab = i; restartRows(); refresh(true); }
            return;
        }
    if (tab == 2) {   // вкладка Log: тап по тексту оновлює його
        if (inside(logHit, p.x, p.y)) refresh(false);
        return;
    }
    if (pageCount() > 1) {
        if (inside(prevHit, p.x, p.y)) { pageOf[tab]--; restartRows(); refresh(true); return; }
        if (inside(nextHit, p.x, p.y)) { pageOf[tab]++; restartRows(); refresh(true); return; }
    }
    for (int i = 0; i < PER_PAGE; i++) {
        size_t n = (size_t)pageOf[tab] * PER_PAGE + i;
        if (n < items.size() && inside(rows[i].hit, p.x, p.y)) {
            if (items[n].locked) return;
            std::function<void()> f = items[n].tap;
            if (f) f();
            refresh(false);   // перемикач плавно доїде сам
            return;
        }
    }
}

// ---------- перебудова (змінився розмір екрана / кут кнопки / масштаб) ----------
static void rebuild() {
    needRebuild = false;
    bool wasOpen = isOpen && paused;
    if (root.go && objAlive(root.go)) {   // знищений Canvas (зміна сцени) чіпати не можна
        setActive(root, false);
        void* a[] = { root.go };
        soft(core("Object"), "Destroy", 1, nullptr, a);
    }
    build();
    if (failed) { LOG("ui: failed"); return; }
    if (paused) {   // відновлюємо видимий стан без анімації
        btnT = 1;
        applyBtn();
        if (wasOpen) {
            isOpen = true; panT = 1; rowsT = 9;
            setActive(dim, true);
            setActive(panelRoot, true);
            applyPanel();
        }
    }
}

static void fpsUpdate(float rawDt) {
    static float acc;
    static int frames;
    if (rawDt > 0.25f) return;   // пропуск після простою
    acc += rawDt;
    frames++;
    if (acc < 0.5f) return;
    int f = (int)(frames / acc + 0.5f);
    acc = 0; frames = 0;
    const char* col = f >= 50 ? "#5EEAD4" : f >= 30 ? "#FBBF24" : "#F87171";
    setText(fpsText, std::string("<color=") + col + "><b>" + std::to_string(f) + "</b></color> FPS");
}

// ---------- головний цикл (щокадру) ----------
static void tick() {
    static bool inited;
    if (!inited) { inited = true; initHooks(); }
    if (failed) return;

    // пауза з гістерезисом у 3 кадри, щоб не мигало на переходах
    static int streak;
    bool edge = false;
    bool now = isPaused();
    if (now != paused) {
        if (++streak >= 3) {
            paused = now;
            streak = 0;
            edge = true;
            static int logs;
            if (logs++ < 60) LOG("ui: %s (timeScale %.2f)", paused ? "shown" : "hidden", lastTs);
            if (!paused) isOpen = false;
        }
    } else streak = 0;

    if (!ready) {
        if (!paused && !cfg.fps) return;   // інтерфейс будується при першому показі, а не під час гри
        build();
        if (failed) { LOG("ui: failed"); return; }
        ready = true;
        edge = false;
        LOG("ui: ready");
    }
    // простій: ні меню, ні анімацій, ні FPS-лічильника. Нуль роботи.
    if (!paused && btnT == 0 && panT == 0 && !cfg.fps) { setActive(root, false); return; }

    using clk = std::chrono::steady_clock;
    static clk::time_point last = clk::now();
    clk::time_point t = clk::now();
    float rawDt = std::chrono::duration<float>(t - last).count();
    last = t;
    float dt = rawDt > 0.05f ? 0.05f : rawDt;

    // роздільна здатність гри може змінитись (меню <-> гра): тоді розкладку треба збудувати заново
    static int cnt, checks;
    if (needRebuild) rebuild();
    else if (paused && (edge || ++cnt % 30 == 0)) {
        int w = 0, h = 0;
        screenSize(w, h);
        bool dead = root.go && !objAlive(root.go);   // Unity міг знищити Canvas разом зі сценою
        bool resized = w != (int)W || h != (int)H;
        if (edge && checks++ < 40)
            LOG("ui: show check: screen %dx%d (built for %dx%d), canvas %s", w, h, (int)W, (int)H, dead ? "DESTROYED" : "alive");
        if (dead || resized) {
            LOG("ui: %s, rebuilding", dead ? "canvas was destroyed" : "screen size changed");
            rebuild();
        }
    }
    if (failed) return;
    setActive(root, true);
    if (cfg.fps) fpsUpdate(rawDt);
    if (paused && mouseDown()) handleTap();

    float btnGoal = paused ? 1.f : 0.f, panGoal = (paused && isOpen) ? 1.f : 0.f;
    float k = cfg.anim ? 1.f : 0.001f;   // без анімацій усе стає на місце миттєво
    if (btnT != btnGoal) {
        btnT = approach(btnT, btnGoal, dt / ((btnGoal > btnT ? 0.38f : 0.2f) * k));
        applyBtn();
    }
    if (panT != panGoal) {
        bool opening = panT == 0;
        panT = approach(panT, panGoal, dt / ((panGoal > panT ? 0.34f : 0.18f) * k));
        if (opening) { setActive(dim, true); setActive(panelRoot, true); restartRows(); }
        applyPanel();
        if (panT == 0) { setActive(dim, false); setActive(panelRoot, false); }
    }
    if (panT > 0) {
        if (rowsT < 1.3f) { rowsT += dt; applyRows(); }   // рядки з'являються по черзі
        for (int i = 0; i < PER_PAGE; i++) {                // плавні перемикачі
            size_t n = (size_t)pageOf[tab] * PER_PAGE + i;
            if (tab == 2 || n >= items.size() || items[n].kind != 0) continue;
            float goal = items[n].on ? 1.f : 0.f;
            if (rows[i].tog != goal) {
                rows[i].tog = approach(rows[i].tog, goal, dt * (cfg.anim ? 7.f : 1000.f));
                applyToggle(rows[i]);
            }
        }
    }
    // меню зникло повністю: лишаємо Canvas увімкненим тільки заради FPS-лічильника
    if (!paused && btnT == 0 && panT == 0) setActive(root, cfg.fps);
}

}  // namespace ui
