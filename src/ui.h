// GGLoader UI v2: меню модів, яке з'являється на паузі гри (uGUI через il2cpp).
// Поза паузою інтерфейс повністю вимкнений і коштує один виклик Time.timeScale за кадр.
#pragma once
#include <cctype>
#include <chrono>
#include <cmath>
#include <unordered_map>

struct Mod {
    std::string name, version, author, desc;
    void (*update)();
    bool enabled;
    bool locked = false;   // PC .dll-мод: показується, але ввімкнути не можна
};
static std::vector<Mod> mods;
static std::string modsPath;
static void save_state();  // modloader.cpp: запам'ятовує вимкнені моди

static void* (*object_new)(void*);
static void* (*resolve_icall)(const char*);
static void* (*class_get_type)(void*);
static void* (*type_get_object)(void*);
static uintptr_t (*gchandle_new)(void*, bool);
static void* (*array_new)(void*, uintptr_t);

namespace ui {

static const int PER_PAGE = 4;
struct Rect { float x, y, w, h; };
struct Node {
    void *go = nullptr, *rt = nullptr, *img = nullptr, *cg = nullptr;
    float alpha = -1, x = -1e9f, y = -1e9f;
    bool on = true;
};
struct Row {
    Node card, track, knob;
    void *stripe = nullptr, *head = nullptr, *sub = nullptr, *avImg = nullptr, *avLbl = nullptr;
    unsigned avCol = 0;
    float tog = 0, y = 0;
    Rect hit{};
};

// ---------- палітра ----------
static const unsigned C_PANEL = 0x12151CF8, C_CARD = 0x1B202BFF, C_TEXT = 0xF1F4F9FF, C_DIM = 0x8E97AAFF,
    C_BTN = 0x262B38FF, C_INK = 0x0B1014FF, C_TRACK_OFF = 0x373E4DFF, C_KNOB_OFF = 0x9AA3B5FF,
    C_KNOB_ON = 0xFFFFFFFF, C_STRIPE_OFF = 0x373E4DFF;
// акцентний колір залежить від теми (вкладка Settings)
static const unsigned THEMES[5] = { 0x2DD4BFFF, 0x60A5FAFF, 0xA78BFAFF, 0xF472B6FF, 0xFBBF24FF };
static const float SIZE_MUL[3] = { 1.0f, 0.85f, 0.7f };
static const unsigned AVATARS[6] = { 0x2DD4BFFF, 0x60A5FAFF, 0xA78BFAFF, 0xF472B6FF, 0xFBBF24FF, 0x4ADE80FF };
static int themeIdx, sizeIdx;
static unsigned C_ACCENT = 0x2DD4BFFF, C_TRACK_ON = 0x14B8A6FF, C_STRIPE_ON = 0x2DD4BFFF;
static unsigned darken(unsigned c, float f) {
    unsigned r = (unsigned)(((c >> 24) & 255) * f), g = (unsigned)(((c >> 16) & 255) * f), b = (unsigned)(((c >> 8) & 255) * f);
    return (r << 24) | (g << 16) | (b << 8) | 0xFF;
}
static void applyTheme() {
    C_ACCENT = C_STRIPE_ON = THEMES[themeIdx];
    C_TRACK_ON = darken(C_ACCENT, 0.82f);
}
static unsigned ACC_SOFT() { return (C_ACCENT & 0xFFFFFF00u) | 0x88u; }
static std::string hexColor(unsigned c) { char b[16]; snprintf(b, sizeof(b), "#%06X", c >> 8); return b; }

// ---------- стан ----------
static bool failed, ready, paused, isOpen, shown, noPauseInfo, roundOk, spriteOk;
static float s = 1, W, H;
static int page;
static float btnT, panT, rowsT = 99;

static void *font, *roundTex;
static void *kGO, *kTransform, *kRect, *kImage, *kText, *kGraphic, *kCG;
static const void *mPos, *mSize, *mAnchMin, *mAnchMax, *mPivot, *mColor, *mActive, *mText, *mAlpha,
    *mSprite, *mType;
static void (*fAlpha)(void*, float);
static float (*fTimeScale)();
static bool (*fMouseDown)(int);
static const void *mTimeScale, *mMouseDown, *mMousePos;

static Node root, dim, btn, panelRoot, pager, emptyBox;
static Row rows[PER_PAGE];
static void *subTitle, *pageText;
static Rect btnHit, panelHit, closeHit, prevHit, nextHit;
static float btnX, btnY, panX, panY;

// нове: вкладки, налаштування, лічильник FPS, графік, привітання
static int tab;   // 0 Mods, 1 Info, 2 Settings
static Node tabNode[3], infoRoot, setRoot, fpsHolder, toast, themeRing;
static Node sizeChip[3], themeDot[5];
static void *tabLbl[3], *sizeLbl[3];
static Rect tabHit[3], sizeHit[3], themeHit[5];
static void *infoText, *perfText, *fpsLabel;
static Row fpsRow, toastRow;
static const int HIST = 40;
static Node bars[HIST];
static float hist[HIST], barH[HIST], graphH, graphBW, curFps;
static unsigned barC[HIST];
static int histN;
static bool fpsOn, toastOn = true, cfgLoaded, toastDone, pendingRebuild;
static float toastT = -1, toastX, toastY;
static unsigned epoch, builtEpoch;

// ---------- il2cpp: класи й методи (все кешується) ----------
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
    if (n.on == v) return;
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

// ---------- заокруглені кути: одна текстура 9-slice, різні радіуси через pixelsPerUnit ----------
static const int TR = 64;   // радіус кута в текстурі (великий, щоб краї були гладкими)
static std::unordered_map<int, void*> sprites;

static void* makeTexture() {
    void* kT = core("Texture2D");
    const void* ctor = meth(kT, ".ctor", 2);
    if (!ctor) return nullptr;
    const int T = TR * 2 + 4;
    std::vector<uint8_t> px(T * T * 4, 255);
    for (int y = 0; y < T; y++)
        for (int x = 0; x < T; x++) {
            float fx = x + .5f, fy = y + .5f;
            float dx = fmaxf(fmaxf(TR - fx, fx - (T - TR)), 0.f), dy = fmaxf(fmaxf(TR - fy, fy - (T - TR)), 0.f);
            float a = clamp01(TR - sqrtf(dx * dx + dy * dy) + .5f);
            px[(y * T + x) * 4 + 3] = (uint8_t)(a * 255.f + .5f);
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
    if (!filled) {
        const void* setPx = meth(kT, "SetPixel", 3);
        if (!setPx) return nullptr;
        for (int y = 0; y < T; y++)
            for (int x = 0; x < T; x++) {
                float c[4] = { 1, 1, 1, px[(y * T + x) * 4 + 3] / 255.f };
                void* a[] = { &x, &y, c };
                invoke(setPx, tex, a);
            }
    }
    if (const void* ap = meth(kT, "Apply", 0)) invoke(ap, tex, nullptr);
    else {
        bool t = true, f = false;
        void* a[] = { &t, &f };
        soft(kT, "Apply", 2, tex, a);
    }
    int clampMode = 1, bilinear = 1;
    void* wa[] = { &clampMode };
    soft(core("Texture"), "set_wrapMode", 1, tex, wa);
    void* fa[] = { &bilinear };
    soft(core("Texture"), "set_filterMode", 1, tex, fa);   // згладжене масштабування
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

// ---------- вміст ----------
static int pageCount() { return mods.empty() ? 1 : ((int)mods.size() + PER_PAGE - 1) / PER_PAGE; }

static void applyToggle(Row& r) {
    float e = easeInOut(r.tog);
    paint(r.track.img, mix(C_TRACK_OFF, C_TRACK_ON, e));
    paint(r.knob.img, mix(C_KNOB_OFF, C_KNOB_ON, e));
    if (r.stripe) paint(r.stripe, mix(C_STRIPE_OFF, C_STRIPE_ON, e));
    if (r.avImg) paint(r.avImg, mix(C_STRIPE_OFF, r.avCol, e));
    if (r.avLbl) paint(r.avLbl, mix(C_DIM, C_INK, e));
    setPos(r.knob, (4 + 30 * e) * s, 4 * s);
}

static void refresh(bool snap) {
    int pages = pageCount();
    page = ((page % pages) + pages) % pages;
    int act = 0;
    for (auto& m : mods) if (m.enabled) act++;
    setText(subTitle, std::to_string(mods.size()) + " installed  \xC2\xB7  " + std::to_string(act) + " active");
    for (int i = 0; i < PER_PAGE; i++) {
        size_t n = (size_t)page * PER_PAGE + i;
        Row& r = rows[i];
        setActive(r.card, n < mods.size() && tab == 0);
        if (n >= mods.size()) continue;
        Mod& m = mods[n];
        std::string head = "<b>" + m.name + "</b>";
        if (m.locked) head += "  <color=#F59E0B>PC</color>";
        else if (!m.version.empty()) head += "  <color=" + hexColor(C_ACCENT) + ">" + std::string(isdigit((unsigned char)m.version[0]) ? "v" : "") + m.version + "</color>";
        std::string sub;
        if (!m.author.empty()) sub += "<color=#8E97AA>by " + m.author + "</color>\n";
        sub += "<color=#B4BCCB>" + m.desc + "</color>";
        setText(r.head, head);
        setText(r.sub, sub);
        unsigned h = 0;
        for (char ch : m.name) h = h * 31 + (unsigned char)ch;
        r.avCol = AVATARS[h % 6];
        char first = m.name.empty() ? '?' : m.name[0];
        setText(r.avLbl, std::string(1, (unsigned char)first < 128 ? (char)toupper((unsigned char)first) : '?'));
        if (snap) r.tog = m.enabled ? 1.f : 0.f;
        applyToggle(r);
    }
    setText(pageText, std::to_string(page + 1) + " / " + std::to_string(pages));
    setActive(pager, pages > 1 && tab == 0);
    setActive(emptyBox, mods.empty() && tab == 0);
}

static bool alive(void* o) {
    static const void* m = meth(core("Object"), "op_Implicit", 1);
    if (!o) return false;
    if (!m) return true;
    void* a[] = { o };
    void* r = invoke(m, nullptr, a);
    return r && *(bool*)((char*)r + 16);
}

static std::string cfgPath() { return "/sdcard/" + modsPath + "/ggloader.cfg"; }
static void loadCfg() {
    if (cfgLoaded) return;
    cfgLoaded = true;
    if (FILE* f = fopen(cfgPath().c_str(), "r")) {
        char line[64];
        while (fgets(line, sizeof(line), f)) {
            int v;
            if (sscanf(line, "fps=%d", &v) == 1) fpsOn = v != 0;
            else if (sscanf(line, "toast=%d", &v) == 1) toastOn = v != 0;
            else if (sscanf(line, "theme=%d", &v) == 1) themeIdx = v < 0 || v > 4 ? 0 : v;
            else if (sscanf(line, "size=%d", &v) == 1) sizeIdx = v < 0 || v > 2 ? 0 : v;
        }
        fclose(f);
    }
}
static void saveCfg() {
    if (FILE* f = fopen(cfgPath().c_str(), "w")) {
        fprintf(f, "fps=%d\ntoast=%d\ntheme=%d\nsize=%d\n", fpsOn ? 1 : 0, toastOn ? 1 : 0, themeIdx, sizeIdx);
        fclose(f);
    }
}

static std::string ascii(void* str) {
    std::string out;
    if (!str) return "?";
    const uint16_t* c = string_chars(str);
    int n = string_length(str);
    for (int i = 0; i < n && i < 80; i++) out += c[i] < 128 ? (char)c[i] : '?';
    return out;
}
static std::string sysStr(const char* cls, const char* getter) {
    return ascii(soft(core(cls), getter, 0, nullptr));
}
static std::string systemInfo() {
    int mem = value<int>(soft(core("SystemInfo"), "get_systemMemorySize", 0, nullptr));
    int act = 0;
    for (auto& m : mods) if (m.enabled) act++;
    auto row = [](const char* k, const std::string& v) { return "<color=#8E97AA>" + std::string(k) + "</color>   " + v + "\n"; };
    return "<b>GGLoader</b>  <color=" + hexColor(C_ACCENT) + ">v2.1</color>\n\n" +
           row("Game      ", sysStr("Application", "get_version") + "  (Unity " + sysStr("Application", "get_unityVersion") + ")") +
           row("Device    ", sysStr("SystemInfo", "get_deviceModel")) +
           row("GPU        ", sysStr("SystemInfo", "get_graphicsDeviceName")) +
           row("Memory   ", std::to_string(mem) + " MB") +
           row("Screen    ", std::to_string((int)W) + " x " + std::to_string((int)H)) +
           row("Mods       ", std::to_string(mods.size()) + " loaded, " + std::to_string(act) + " active");
}

static void updatePerf() {
    float sum = 0, low = 1e9f;
    for (int i = HIST - histN; i < HIST; i++) { sum += hist[i]; low = fminf(low, hist[i]); }
    float avg = histN ? sum / histN : 0;
    if (!histN) low = 0;
    setText(perfText, "<b>Performance</b>   <color=#8E97AA>now " + std::to_string((int)lrintf(curFps)) + "  \xC2\xB7  avg " +
            std::to_string((int)lrintf(avg)) + "  \xC2\xB7  low " + std::to_string((int)lrintf(low)) + " FPS</color>");
    for (int i = 0; i < HIST; i++) {
        float v = i >= HIST - histN ? hist[i] : 0;
        float hgt = fmaxf(3 * s, graphH * fminf(v, 90.f) / 90.f);
        unsigned c = v <= 0 ? C_TRACK_OFF : v >= 50 ? 0x4ADE80FF : v >= 30 ? 0xFACC15FF : 0xF87171FF;
        if (fabsf(hgt - barH[i]) > 0.5f) { barH[i] = hgt; vec2(mSize, bars[i].rt, graphBW * 0.72f, hgt); }
        if (c != barC[i]) { barC[i] = c; paint(bars[i].img, c); }
    }
}

static void destroyUI() {
    if (root.go) { void* a[] = { root.go }; soft(core("Object"), "Destroy", 1, nullptr, a); }
    root = dim = btn = panelRoot = pager = emptyBox = infoRoot = setRoot = fpsHolder = toast = themeRing = Node();
    for (auto& n : tabNode) n = Node();
    for (auto& n : sizeChip) n = Node();
    for (auto& n : themeDot) n = Node();
    for (auto& n : bars) n = Node();
    for (auto& r : rows) r = Row();
    fpsRow = toastRow = Row();
    toastT = -1;
}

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
    void* screen = core("Screen");
    W = (float)value<int>(call(screen, "get_width", 0, nullptr));
    H = (float)value<int>(call(screen, "get_height", 0, nullptr));
    loadCfg();
    applyTheme();
    s = H / 720.f * SIZE_MUL[sizeIdx];
    float insL = 0, insR = 0, insT = 0;   // вирізи екрана (safe area)
    if (void* sa = soft(core("Screen"), "get_safeArea", 0, nullptr)) {
        float* r = (float*)((char*)sa + 16);
        insL = fminf(fmaxf(r[0], 0.f), 200 * s);
        insR = fminf(fmaxf(W - (r[0] + r[2]), 0.f), 200 * s);
        insT = fminf(fmaxf(H - (r[1] + r[3]), 0.f), 200 * s);
    }
    const float mR = 28 * s + insR, mT = 28 * s + insT, mL = 18 * s + insL;
    font = find_font();
    if (!font) { LOG("ui: no font"); failed = true; return; }
    roundOk = mSprite && mType;
    if (roundOk && (!roundTex || !alive(roundTex))) { roundTex = makeTexture(); sprites.clear(); }
    roundOk = roundOk && roundTex;
    tab = 0;
    loadCfg();

    // кореневий Canvas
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
    // затемнення за панеллю
    dim = box(root, { 0, 0, W, H }, 0x00000000);

    // ---- кнопка Mods ----
    float bw = 150 * s, bh = 46 * s;
    btnX = W - mR - bw; btnY = H - mT - bh;
    btn = box(root, { btnX, btnY, bw, bh }, 0x00000000);
    btn.cg = addTo(btn.go, kCG, false);
    box(btn, { 0, 0, bw, bh }, C_ACCENT, bh / 2);
    box(btn, { 2.5f * s, 2.5f * s, bw - 5 * s, bh - 5 * s }, 0x10131AF6, (bh - 5 * s) / 2);
    for (int i = 0; i < 4; i++) {   // іконка 2x2
        float gx = 20 * s + (i % 2) * 10 * s, gy = (bh - 17 * s) / 2 + (i / 2) * 10 * s;
        box(btn, { gx, gy, 7 * s, 7 * s }, i == 3 ? ACC_SOFT() : C_ACCENT, 2 * s);
    }
    label(btn, { 46 * s, 0, 64 * s, bh }, "<b>Mods</b>", 19, 3);
    float bd = 24 * s;
    box(btn, { bw - 14 * s - bd, (bh - bd) / 2, bd, bd }, C_ACCENT, bd / 2);
    label(btn, { bw - 14 * s - bd, (bh - bd) / 2, bd, bd }, "<b>" + std::to_string(mods.size()) + "</b>", 14, 4, C_INK);
    btnHit = { btnX - 8 * s, btnY - 8 * s, bw + 16 * s, bh + 16 * s };

    // ---- панель ----
    float pw = 560 * s, ph = 590 * s;
    panX = W - mR - pw; panY = btnY - 12 * s - ph;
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
    for (int i = 0; i < 4; i++)
        box(panelRoot, { (22 + (i % 2) * 15) * s, ph - (55 - (i / 2) * 15) * s, 11 * s, 11 * s }, i == 3 ? ACC_SOFT() : C_ACCENT, 3 * s);
    label(panelRoot, { 64 * s, ph - 52 * s, 250 * s, 36 * s }, "<b>Mods</b>", 24, 3);
    subTitle = label(panelRoot, { 64 * s, ph - 76 * s, 250 * s, 22 * s }, "", 14, 3, C_DIM);
    float cb = 40 * s;
    Rect cr = { pw - 24 * s - cb, ph - 42 * s - cb / 2, cb, cb };
    Node closeBtn = box(panelRoot, cr, C_BTN, cb / 2);
    label(closeBtn, { 0, 0, cb, cb * 1.05f }, "\xC3\x97", 28, 4);
    closeHit = { panX + cr.x - 10 * s, panY + cr.y - 10 * s, cb + 20 * s, cb + 20 * s };
    box(panelRoot, { 20 * s, ph - 84 * s, pw - 40 * s, 1.5f * s }, 0xFFFFFF14);

    // рядки модів
    for (int i = 0; i < PER_PAGE; i++) {
        Row& r = rows[i];
        float rw = pw - 32 * s, rh = 96 * s;
        Rect rr = { 16 * s, ph - 192 * s - i * 106 * s, rw, rh };
        r.y = rr.y;
        r.card = box(panelRoot, rr, C_CARD, 14 * s);
        r.card.cg = addTo(r.card.go, kCG, false);
        Node av = box(r.card, { 14 * s, (rh - 48 * s) / 2, 48 * s, 48 * s }, C_STRIPE_OFF, 24 * s);
        r.avImg = av.img;
        r.avLbl = label(av, { 0, 0, 48 * s, 48 * s * 1.05f }, "", 22, 4, C_INK);
        r.head = label(r.card, { 74 * s, 52 * s, rw - 74 * s - 96 * s, 34 * s }, "", 20, 3);
        r.sub = label(r.card, { 74 * s, 8 * s, rw - 74 * s - 96 * s, 46 * s }, "", 15, 0);
        float tw = 62 * s, th = 34 * s;
        r.track = box(r.card, { rw - 16 * s - tw, (rh - th) / 2, tw, th }, C_TRACK_OFF, th / 2);
        r.knob = box(r.track, { 4 * s, 4 * s, 26 * s, 26 * s }, C_KNOB_OFF, 13 * s);
        r.hit = { panX + rr.x, panY + rr.y, rr.w, rr.h };
    }

    // перемикач сторінок
    pager = box(panelRoot, { 0, 0, pw, 80 * s }, 0x00000000);
    Rect pr = { pw / 2 - 132 * s, 16 * s, 64 * s, 46 * s }, nr = { pw / 2 + 68 * s, 16 * s, 64 * s, 46 * s };
    Node pb = box(pager, pr, C_CARD, 14 * s), nb = box(pager, nr, C_CARD, 14 * s);
    label(pb, { 0, 0, pr.w, pr.h * 1.05f }, "\xE2\x80\xB9", 30, 4);
    label(nb, { 0, 0, nr.w, nr.h * 1.05f }, "\xE2\x80\xBA", 30, 4);
    pageText = label(pager, { pw / 2 - 60 * s, 16 * s, 120 * s, 46 * s }, "", 18, 4, C_DIM);
    prevHit = { panX + pr.x, panY + pr.y - 6 * s, pr.w, pr.h + 12 * s };
    nextHit = { panX + nr.x, panY + nr.y - 6 * s, nr.w, nr.h + 12 * s };

    // порожній список
    emptyBox = box(panelRoot, { 0, 0, pw, ph - 84 * s }, 0x00000000);
    label(emptyBox, { 0, 0, pw, ph - 84 * s }, "<b>No mods installed</b>\n<color=#8E97AA><size=" + std::to_string((int)(15 * s)) +
          ">Drop .so mods into the mods folder</size></color>", 20, 4);

    // ---- вкладки ----
    {
        static const char* names[3] = { "Mods", "Info", "Settings" };
        static const float wd[3] = { 62, 56, 82 };
        float tph = 34 * s, ty = ph - 42 * s - tph / 2;
        float x = pw - 24 * s - cb - 14 * s - (wd[0] + wd[1] + wd[2] + 12) * s;
        for (int i = 0; i < 3; i++) {
            float w = wd[i] * s;
            tabNode[i] = box(panelRoot, { x, ty, w, tph }, i == 0 ? C_ACCENT : C_BTN, tph / 2);
            tabLbl[i] = label(tabNode[i], { 0, 0, w, tph * 1.05f }, std::string("<b>") + names[i] + "</b>", 14, 4,
                              i == 0 ? C_INK : C_DIM);
            tabHit[i] = { panX + x - 3 * s, panY + ty - 6 * s, w + 6 * s, tph + 12 * s };
            x += w + 6 * s;
        }
    }
    const float rw = pw - 32 * s, rh = 96 * s;

    // ---- вкладка Info: система + графік продуктивності ----
    infoRoot = box(panelRoot, { 0, 0, pw, ph - 90 * s }, 0x00000000);
    {
        Node sys = box(infoRoot, { 16 * s, ph - 280 * s, rw, 180 * s }, C_CARD, 14 * s);
        infoText = label(sys, { 22 * s, 10 * s, rw - 44 * s, 160 * s }, "", 16, 0);
        float ch = ph - 308 * s;
        Node perf = box(infoRoot, { 16 * s, 16 * s, rw, ch }, C_CARD, 14 * s);
        perfText = label(perf, { 22 * s, ch - 46 * s, rw - 44 * s, 34 * s }, "<b>Performance</b>", 16, 3);
        float gx = 22 * s, gy = 20 * s, gw = rw - 44 * s;
        graphH = ch - 90 * s;
        graphBW = gw / HIST;
        box(perf, { gx, gy + graphH * 60.f / 90.f, gw, 1.5f * s }, 0xFFFFFF26);   // лінія 60 FPS
        for (int i = 0; i < HIST; i++) {
            barH[i] = 3 * s;
            barC[i] = C_TRACK_OFF;
            bars[i] = box(perf, { gx + i * graphBW + graphBW * 0.14f, gy, graphBW * 0.72f, 3 * s }, C_TRACK_OFF, graphBW * 0.36f);
        }
    }
    setActive(infoRoot, false);

    // ---- вкладка Settings ----
    setRoot = box(panelRoot, { 0, 0, pw, ph - 90 * s }, 0x00000000);
    {
        const float tw = 62 * s, th = 34 * s;
        auto toggleCard = [&](Row& r, float y, const char* title, const char* sub, bool on) {
            Rect rr = { 16 * s, y, rw, rh };
            r.y = rr.y;
            r.card = box(setRoot, rr, C_CARD, 14 * s);
            r.stripe = box(r.card, { 10 * s, 24 * s, 4 * s, 48 * s }, C_STRIPE_OFF, 2 * s).img;
            r.head = label(r.card, { 26 * s, 52 * s, rw - 26 * s - 96 * s, 34 * s }, std::string("<b>") + title + "</b>", 20, 3);
            r.sub = label(r.card, { 26 * s, 8 * s, rw - 26 * s - 96 * s, 46 * s },
                          std::string("<color=#B4BCCB>") + sub + "</color>", 15, 0);
            r.track = box(r.card, { rw - 16 * s - tw, (rh - th) / 2, tw, th }, C_TRACK_OFF, th / 2);
            r.knob = box(r.track, { 4 * s, 4 * s, 26 * s, 26 * s }, C_KNOB_OFF, 13 * s);
            r.hit = { panX + rr.x, panY + rr.y, rr.w, rr.h };
            r.tog = on ? 1.f : 0.f;
            applyToggle(r);
        };
        toggleCard(fpsRow, ph - 192 * s, "FPS counter", "Show the frame rate in the top-left corner", fpsOn);
        toggleCard(toastRow, ph - 298 * s, "Welcome message", "Show a short banner when the game starts", toastOn);

        float sy = ph - 404 * s;
        Node sc = box(setRoot, { 16 * s, sy, rw, rh }, C_CARD, 14 * s);
        label(sc, { 22 * s, 56 * s, rw - 44 * s, 32 * s }, "<b>Interface size</b>", 20, 3);
        static const char* sn[3] = { "Normal", "Compact", "Mini" };
        for (int i = 0; i < 3; i++) {
            Rect cr = { 22 * s + i * 116 * s, 12 * s, 108 * s, 38 * s };
            sizeChip[i] = box(sc, cr, i == sizeIdx ? C_ACCENT : C_BTN, 19 * s);
            sizeLbl[i] = label(sizeChip[i], { 0, 0, cr.w, cr.h * 1.05f }, sn[i], 15, 4, i == sizeIdx ? C_INK : C_DIM);
            sizeHit[i] = { panX + 16 * s + cr.x, panY + sy + cr.y - 4 * s, cr.w, cr.h + 8 * s };
        }

        float ay = ph - 510 * s;
        Node ac = box(setRoot, { 16 * s, ay, rw, rh }, C_CARD, 14 * s);
        label(ac, { 22 * s, 56 * s, rw - 44 * s, 32 * s }, "<b>Accent color</b>", 20, 3);
        themeRing = box(ac, { 22 * s + themeIdx * 54 * s - 4 * s, 8 * s, 46 * s, 46 * s }, 0xFFFFFFFF, 23 * s);
        for (int i = 0; i < 5; i++) {
            Rect dr = { 22 * s + i * 54 * s, 12 * s, 38 * s, 38 * s };
            themeDot[i] = box(ac, dr, THEMES[i], 19 * s);
            themeHit[i] = { panX + 16 * s + dr.x - 6 * s, panY + ay + dr.y - 6 * s, dr.w + 12 * s, dr.h + 12 * s };
        }
    }
    setActive(setRoot, false);

    // ---- лічильник FPS (зверху зліва) ----
    fpsHolder = box(root, { mL, H - insT - 66 * s, 260 * s, 50 * s }, 0x00000000);
    fpsLabel = label(fpsHolder, { 0, 0, 260 * s, 50 * s }, "", 24, 3, C_ACCENT);
    {   // порожній прозорий блок не має перехоплювати дотики в грі
        bool off = false;
        void* a[] = { &off };
        soft(kGraphic, "set_raycastTarget", 1, fpsHolder.img, a);
    }
    setActive(fpsHolder, fpsOn);

    // ---- привітання ----
    {
        float tw = 400 * s, th = 56 * s;
        toastX = (W - tw) / 2; toastY = H - mT - th;
        toast = box(root, { toastX, toastY, tw, th }, 0x00000000);
        toast.cg = addTo(toast.go, kCG, false);
        box(toast, { 0, 0, tw, th }, C_ACCENT, th / 2);
        box(toast, { 2.5f * s, 2.5f * s, tw - 5 * s, th - 5 * s }, 0x10131AFA, (th - 5 * s) / 2);
        label(toast, { 0, 0, tw, th * 1.05f },
              "<b>GGLoader</b>  <color=#8E97AA>\xC2\xB7</color>  " + std::to_string(mods.size()) + (mods.size() == 1 ? " mod loaded" : " mods loaded"), 19, 4);
        setAlpha(toast, 0);
        setActive(toast, false);
    }
    builtEpoch = epoch;

    refresh(true);

    // початковий стан: усе сховано, кнопка чекає на анімацію появи
    setActive(dim, false);
    setActive(panelRoot, false);
    btnT = panT = 0;
    setAlpha(btn, 0);
    setPos(btn, btnX + 70 * s, btnY);
    LOG("ui: built %dx%d, rounded corners %s", (int)W, (int)H, spriteOk ? "on" : "off (flat)");
}

// ---------- введення ----------
static bool inside(const Rect& r, float x, float y) { return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h; }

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
// Головне меню = гравця (об'єкта PLAYER) ще немає в сцені або сцена називається "MainMenu".
// Перевіряємо раз на 15 кадрів; зміни пишемо в лог, щоб було видно назву сцени.
static bool inMainMenu() {
    static bool init, cached;
    static int frame;
    static const void *mActive, *mName, *mFind;
    static std::string lastScene = "?";
    static int lastPlayer = -1;
    if (!init) {
        init = true;
        void* mgr = klass("UnityEngine.CoreModule.dll", "UnityEngine.SceneManagement", "SceneManager");
        void* scene = klass("UnityEngine.CoreModule.dll", "UnityEngine.SceneManagement", "Scene");
        mActive = meth(mgr, "GetActiveScene", 0);
        mName = meth(scene, "get_name", 0);
        mFind = meth(core("GameObject"), "Find", 1);
        LOG("ui: main menu detect scene=%s find=%s", mActive && mName ? "on" : "off", mFind ? "on" : "off");
    }
    if (frame++ % 15) return cached;

    std::string name = "?";
    if (mActive && mName) {
        void* sc = invoke(mActive, nullptr, nullptr);
        void* nm = sc ? invoke(mName, sc, nullptr) : nullptr;
        if (nm) {
            const uint16_t* c = string_chars(nm);
            int n = string_length(nm);
            name.clear();
            for (int i = 0; i < n && i < 40; i++) name += c[i] < 128 ? (char)c[i] : '?';
        }
    }
    int player = -1;
    if (mFind) {
        void* arg[] = { string_new("PLAYER") };
        player = invoke(mFind, nullptr, arg) ? 1 : 0;
    }
    bool menu = name == "MainMenu" || player == 0;
    if (player != lastPlayer && lastPlayer != -1) epoch++;   // нова сцена: інтерфейс треба перебудувати
    if (name != lastScene || player != lastPlayer) {
        lastScene = name;
        lastPlayer = player;
        LOG("ui: scene '%s', player %d, menu %d", name.c_str(), player, (int)menu);
    }
    return cached = menu;
}
static bool isPaused() {
    if (noPauseInfo) return true;
    if (inMainMenu()) return true;   // у головному меню кнопка теж видима
    float ts = fTimeScale ? fTimeScale() : value<float>(invoke(mTimeScale, nullptr, nullptr));
    return ts < 0.001f;
}
static bool mouseDown() {
    if (fMouseDown) return fMouseDown(0);
    if (!mMouseDown) return false;
    int b = 0;
    void* a[] = { &b };
    return value<bool>(invoke(mMouseDown, nullptr, a));
}

static void setTab(int t) {
    tab = t;
    for (int i = 0; i < 3; i++) {
        paint(tabNode[i].img, i == t ? C_ACCENT : C_BTN);
        paint(tabLbl[i], i == t ? C_INK : C_DIM);
    }
    setActive(infoRoot, t == 1);
    setActive(setRoot, t == 2);
    if (t == 1) { setText(infoText, systemInfo()); updatePerf(); }
    refresh(true);
    rowsT = 0;
}

static void openPanel(bool v) {
    isOpen = v;
    if (v) rowsT = 0;
}

static void handleTap() {
    struct V3 { float x, y, z; };
    V3 p = value<V3>(invoke(mMousePos, nullptr, nullptr));
    if (btnT > 0.5f && inside(btnHit, p.x, p.y)) { openPanel(!isOpen); return; }
    if (!isOpen) return;
    if (!inside(panelHit, p.x, p.y) || inside(closeHit, p.x, p.y)) { openPanel(false); return; }
    for (int i = 0; i < 3; i++)
        if (inside(tabHit[i], p.x, p.y)) { if (tab != i) setTab(i); return; }
    if (tab == 1) return;
    if (tab == 2) {
        if (inside(fpsRow.hit, p.x, p.y)) { fpsOn = !fpsOn; setActive(fpsHolder, fpsOn); saveCfg(); return; }
        if (inside(toastRow.hit, p.x, p.y)) { toastOn = !toastOn; saveCfg(); return; }
        for (int i = 0; i < 3; i++)
            if (inside(sizeHit[i], p.x, p.y)) {
                if (sizeIdx != i) { sizeIdx = i; saveCfg(); pendingRebuild = true; }
                return;
            }
        for (int i = 0; i < 5; i++)
            if (inside(themeHit[i], p.x, p.y)) {
                if (themeIdx != i) { themeIdx = i; saveCfg(); pendingRebuild = true; }
                return;
            }
        return;
    }
    if (pageCount() > 1) {
        if (inside(prevHit, p.x, p.y)) { page--; refresh(true); rowsT = 0; return; }
        if (inside(nextHit, p.x, p.y)) { page++; refresh(true); rowsT = 0; return; }
    }
    for (int i = 0; i < PER_PAGE; i++) {
        size_t n = (size_t)page * PER_PAGE + i;
        if (n < mods.size() && inside(rows[i].hit, p.x, p.y)) {
            if (mods[n].locked) return;
            mods[n].enabled = !mods[n].enabled;
            refresh(false);   // перемикач плавно доїде сам
            save_state();
            return;
        }
    }
}

// ---------- головний цикл (щокадру) ----------
static void tick() {
    static bool inited;
    if (!inited) { inited = true; initHooks(); }
    if (failed) return;

    // пауза з гістерезисом у 3 кадри, щоб не мигало на переходах
    static int streak;
    bool now = isPaused();
    if (now != paused) {
        if (++streak >= 3) {
            paused = now;
            streak = 0;
            static int logs;
            if (logs++ < 40) LOG("ui: game %s", paused ? "paused" : "resumed");
            if (paused && ready) {
                if (builtEpoch != epoch || !alive(root.go)) {
                    LOG("ui: rebuilding after scene change");
                    destroyUI();
                    build();
                    if (failed) { LOG("ui: rebuild failed"); return; }
                }
                setActive(root, true);
                shown = true;
            }
            if (!paused) isOpen = false;
        }
    } else streak = 0;

    if (!ready) {
        if (!paused) return;   // інтерфейс будується при першій паузі, а не під час гри
        build();
        if (failed) { LOG("ui: failed"); return; }
        ready = shown = true;
        LOG("ui: ready");
        if (!toastDone) { toastDone = true; if (toastOn) toastT = 0; }
    }
    if (!shown) return;

    using clk = std::chrono::steady_clock;
    static clk::time_point last = clk::now();
    clk::time_point t = clk::now();
    float dt = std::chrono::duration<float>(t - last).count();
    last = t;
    float rawDt = dt;
    if (dt > 0.05f) dt = 0.05f;

    // зміна теми чи розміру: перебудовуємо інтерфейс і повертаємо панель на місце
    if (pendingRebuild) {
        pendingRebuild = false;
        int keepTab = tab;
        bool keepOpen = isOpen;
        destroyUI();
        build();
        if (failed) { LOG("ui: rebuild failed"); return; }
        setActive(root, true);
        shown = true;
        btnT = 1;
        setAlpha(btn, 1);
        setPos(btn, btnX, btnY);
        setTab(keepTab);
        isOpen = keepOpen;
        return;
    }

    if (paused && mouseDown()) handleTap();

    float btnGoal = paused ? 1.f : 0.f, panGoal = (paused && isOpen) ? 1.f : 0.f;
    bool moving = false;
    setActive(btn, paused || btnT > 0.001f);
    if (btnT != btnGoal) {
        btnT = approach(btnT, btnGoal, dt / (btnGoal > btnT ? 0.38f : 0.2f));
        setPos(btn, btnX + (1 - easeBack(btnT)) * 70 * s, btnY);
        setAlpha(btn, easeOut(btnT));
        moving = true;
    }
    if (panT != panGoal) {
        bool opening = panT == 0;
        panT = approach(panT, panGoal, dt / (panGoal > panT ? 0.34f : 0.18f));
        if (opening) { setActive(dim, true); setActive(panelRoot, true); rowsT = 0; }
        float e = easeOut(panT);
        setPos(panelRoot, panX, panY + (1 - e) * 26 * s);
        setAlpha(panelRoot, e);
        static unsigned lastDim = 0xFFFF;
        unsigned d = (unsigned)(e * 125.f);
        if (d != lastDim) { lastDim = d; paint(dim.img, d); }
        if (panT == 0) { setActive(dim, false); setActive(panelRoot, false); }
        moving = true;
    }
    if (panT > 0) {
        if (rowsT < 1.3f) {   // поява рядків по черзі
            rowsT += dt;
            for (int i = 0; i < PER_PAGE; i++) {
                float a = easeOut((rowsT - 0.10f - i * 0.055f) / 0.30f);
                setPos(rows[i].card, 16 * s + (1 - a) * 34 * s, rows[i].y);
                setAlpha(rows[i].card, a);
            }
            moving = true;
        }
        for (int i = 0; i < PER_PAGE; i++) {   // плавні перемикачі
            size_t n = (size_t)page * PER_PAGE + i;
            if (n >= mods.size()) continue;
            float goal = mods[n].enabled ? 1.f : 0.f;
            if (rows[i].tog != goal) {
                rows[i].tog = approach(rows[i].tog, goal, dt * 7.f);
                applyToggle(rows[i]);
                moving = true;
            }
        }
    }
    if (panT > 0 && tab == 2) {
        Row* two[2] = { &fpsRow, &toastRow };
        bool goals[2] = { fpsOn, toastOn };
        for (int i = 0; i < 2; i++) {
            float goal = goals[i] ? 1.f : 0.f;
            if (two[i]->tog != goal) { two[i]->tog = approach(two[i]->tog, goal, dt * 7.f); applyToggle(*two[i]); moving = true; }
        }
    }

    // вимірювання FPS (кожні 0.25 с): лічильник, графік
    {
        static float acc, frames;
        if (rawDt < 0.5f) { acc += rawDt; frames += 1; }
        if (acc >= 0.25f) {
            curFps = frames / acc;
            acc = frames = 0;
            memmove(hist, hist + 1, sizeof(float) * (HIST - 1));
            hist[HIST - 1] = curFps;
            if (histN < HIST) histN++;
            if (fpsOn) {
                const char* col = curFps >= 50 ? "#4ADE80" : curFps >= 30 ? "#FACC15" : "#F87171";
                setText(fpsLabel, "<b><color=" + std::string(col) + ">" + std::to_string((int)lrintf(curFps)) + "</color></b> <color=#8E97AA>FPS</color>");
            }
            if (panT > 0.5f && tab == 1) updatePerf();
        }
    }

    // привітання на початку: плавна поява, пауза, зникання
    if (toastT >= 0) {
        toastT += dt;
        float a = toastT < 0.35f ? easeOut(toastT / 0.35f) : toastT < 3.6f ? 1.f : 1.f - clamp01((toastT - 3.6f) / 0.6f);
        if (toastT == dt) setActive(toast, true);
        setPos(toast, toastX, toastY + (1 - clamp01(toastT / 0.35f)) * 24 * s);
        setAlpha(toast, a);
        if (toastT >= 4.2f) { toastT = -1; setActive(toast, false); }
        else moving = true;
    }

    // після зникнення кнопки та панелі вимикаємо весь Canvas (якщо лічильник FPS не потрібен)
    if (!paused && !moving && btnT == 0 && panT == 0 && !fpsOn) { setActive(root, false); shown = false; }
}

}  // namespace ui
