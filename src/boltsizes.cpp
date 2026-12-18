// DisplayBoltSizes (автор оригіналу для ПК: AToxicNinja) — порт для GGLoader.
// Показує розмір болта, коли тримаєш гайковий ключ.
// Mode: file mods/boltsizes.cfg, line mode=N
// 0 = "Size N" (original), 1 = Big/Small, 2 = Slightly/Way, 3 = exact wrench (default)
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include "modapi.h"

static const ModApi* api;
static const char* PM = "PlayMaker.dll";
static const char* CORE = "UnityEngine.CoreModule.dll";

static const void *goFind, *getComponents, *getFsmName, *getFsm, *activeState, *fsmGetFloat,
    *floatValue, *stringSet, *stringGet, *isAlive, *globalsInstance, *globalsVars, *varsFloat, *varsString;
static void *fsmType, *toolWrench, *guiText, *boltSize, *component;
static const void *fsmVarsGet, *vFloats, *vBools, *vGOs, *namedName, *boolValue, *goValue, *lastTrans, *transEvent;
static int mode, frames;

static int readMode() {
    char buf[256] = {0};
    FILE* f = fopen("/proc/self/cmdline", "r");
    if (f) { fread(buf, 1, sizeof(buf) - 1, f); fclose(f); }
    std::string path = std::string("/sdcard/Android/data/") + buf + "/files/mods/boltsizes.cfg";
    int m = 3;
    if ((f = fopen(path.c_str(), "r"))) {
        char line[64];
        while (fgets(line, sizeof(line), f)) sscanf(line, "mode=%d", &m);
        fclose(f);
    }
    return m < 0 || m > 3 ? 3 : m;
}

static float getFloat(void* fsmFloat) {
    void* r = api->invoke(floatValue, fsmFloat, nullptr);
    return r ? *(float*)((char*)r + 16) : 0;
}

static std::string getString(void* s) {
    char buf[512];
    api->to_utf8(s, buf, sizeof(buf));
    return buf;
}

MOD_EXPORT void mod_init(const ModApi* a) {
    api = a;
    mode = readMode();
    goFind = api->find_method(CORE, "UnityEngine", "GameObject", "Find", 1);
    getComponents = api->find_method_p(CORE, "UnityEngine", "GameObject", "GetComponents", 1, "System.Type");
    isAlive = api->find_method(CORE, "UnityEngine", "Object", "op_Implicit", 1);
    getFsmName = api->find_method(PM, "", "PlayMakerFSM", "get_FsmName", 0);
    getFsm = api->find_method(PM, "", "PlayMakerFSM", "get_Fsm", 0);
    activeState = api->find_method(PM, "HutongGames.PlayMaker", "Fsm", "get_ActiveStateName", 0);
    fsmGetFloat = api->find_method(PM, "HutongGames.PlayMaker", "Fsm", "GetFsmFloat", 1);
    floatValue = api->find_method(PM, "HutongGames.PlayMaker", "FsmFloat", "get_Value", 0);
    stringSet = api->find_method(PM, "HutongGames.PlayMaker", "FsmString", "set_Value", 1);
    stringGet = api->find_method(PM, "HutongGames.PlayMaker", "FsmString", "get_Value", 0);
    globalsInstance = api->find_method(PM, "", "PlayMakerGlobals", "get_Instance", 0);
    globalsVars = api->find_method(PM, "", "PlayMakerGlobals", "get_Variables", 0);
    varsFloat = api->find_method(PM, "HutongGames.PlayMaker", "FsmVariables", "GetFsmFloat", 1);
    varsString = api->find_method(PM, "HutongGames.PlayMaker", "FsmVariables", "GetFsmString", 1);
    const char* HG = "HutongGames.PlayMaker";
    fsmVarsGet = api->find_method(PM, HG, "Fsm", "get_Variables", 0);
    vFloats = api->find_method(PM, HG, "FsmVariables", "get_FloatVariables", 0);
    vBools = api->find_method(PM, HG, "FsmVariables", "get_BoolVariables", 0);
    vGOs = api->find_method(PM, HG, "FsmVariables", "get_GameObjectVariables", 0);
    namedName = api->find_method(PM, HG, "NamedVariable", "get_Name", 0);
    boolValue = api->find_method(PM, HG, "FsmBool", "get_Value", 0);
    goValue = api->find_method(PM, HG, "FsmGameObject", "get_Value", 0);
    lastTrans = api->find_method(PM, HG, "Fsm", "get_LastTransition", 0);
    transEvent = api->find_method(PM, HG, "FsmTransition", "get_EventName", 0);
    {
        char m[200];
        snprintf(m, sizeof(m), "bolt sizes dbg: vars=%d floats=%d bools=%d gos=%d name=%d boolv=%d gov=%d lastT=%d evt=%d",
                 !!fsmVarsGet, !!vFloats, !!vBools, !!vGOs, !!namedName, !!boolValue, !!goValue, !!lastTrans, !!transEvent);
        api->log(m);
    }
    fsmType = api->keep(api->type_object(PM, "", "PlayMakerFSM"));
    bool ok = goFind && getComponents && isAlive && getFsmName && getFsm && activeState && fsmGetFloat &&
              floatValue && stringSet && stringGet && globalsInstance && globalsVars && varsFloat &&
              varsString && fsmType;
    api->log(ok ? "bolt sizes v1.5 ready" : "bolt sizes: some methods are missing");
    if (!ok) goFind = nullptr;
}

// глобальні змінні PlayMaker
static void findGlobals() {
    void* g = api->invoke(globalsInstance, nullptr, nullptr);
    void* vars = g ? api->invoke(globalsVars, g, nullptr) : nullptr;
    if (!vars) return;
    void* a1[] = { api->new_string("ToolWrenchSize") };
    void* a2[] = { api->new_string("GUIinteraction") };
    toolWrench = api->keep(api->invoke(varsFloat, vars, a1));
    guiText = api->keep(api->invoke(varsString, vars, a2));
    api->log(toolWrench ? "bolt sizes: ToolWrenchSize found" : "bolt sizes: ToolWrenchSize NOT found");
    api->log(guiText ? "bolt sizes: GUIinteraction found" : "bolt sizes: GUIinteraction NOT found");
}

// FSM "Check" на гайковому ключі
static void findFsm() {
    static int misses;
    void* a[] = { api->new_string("PLAYER/Pivot/AnimPivot/Camera/FPSCamera/2Spanner/Raycast") };
    void* go = api->invoke(goFind, nullptr, a);
    if (!go) {
        // the wrench object only exists once the game is loaded: log rarely
        if (misses++ % 30 == 0) api->log("bolt sizes: wrench object not found yet");
        return;
    }
    void* b[] = { fsmType };
    void* arr = api->invoke(getComponents, go, b);
    if (!arr) return;
    size_t n = *(size_t*)((char*)arr + 24);
    // prefer the FSM named "Check"; otherwise any FSM that has the BoltSize variable
    void *best = nullptr, *bestSize = nullptr;
    std::string bestName;
    for (size_t i = 0; i < n; i++) {
        void* c = *(void**)((char*)arr + 32 + i * 8);
        if (!c) continue;
        void* fsm = api->invoke(getFsm, c, nullptr);
        void* p[] = { api->new_string("BoltSize") };
        void* size = fsm ? api->invoke(fsmGetFloat, fsm, p) : nullptr;
        if (!size) continue;
        std::string name = getString(api->invoke(getFsmName, c, nullptr));
        if (!best || name == "Check") { best = c; bestSize = size; bestName = name; }
    }
    if (!best) { api->log("bolt sizes: no FSM with BoltSize on the wrench"); return; }
    component = api->keep(best);
    boltSize = api->keep(bestSize);
    api->log(("bolt sizes: using FSM '" + bestName + "'").c_str());
}

static bool alive(void* obj) {
    void* args[] = { obj };
    void* r = api->invoke(isAlive, nullptr, args);
    return r && *(bool*)((char*)r + 16);
}

MOD_EXPORT const char* mod_info() {
    return "Display Bolt Size|1.5|AToxicNinja (port)|Shows the exact wrench size for a bolt while holding a wrench";
}

// Frames to keep the text after the bolt is lost: 0 = hide instantly, higher = less flicker
#define HOLD_FRAMES 3

// FsmGameObject "Bolt" of the Check FSM: non-null while the crosshair is on a bolt
static void* boltVar;
static void findBoltVar(void* fsm) {
    if (!fsmVarsGet || !vGOs || !namedName || !goValue) return;
    void* vars = api->invoke(fsmVarsGet, fsm, nullptr);
    void* arr = vars ? api->invoke(vGOs, vars, nullptr) : nullptr;
    if (!arr) return;
    size_t n = *(size_t*)((char*)arr + 24);
    for (size_t i = 0; i < n && i < 60; i++) {
        void* v = *(void**)((char*)arr + 32 + i * 8);
        void* nm = v ? api->invoke(namedName, v, nullptr) : nullptr;
        if (nm && getString(nm) == "Bolt") { boltVar = api->keep(v); api->log("bolt sizes: Bolt variable found"); return; }
    }
}
static bool boltTargeted() {
    void* g = api->invoke(goValue, boltVar, nullptr);
    return g && alive(g);
}

MOD_EXPORT void mod_update() {
    if (!goFind) return;
    if (component && !alive(component)) component = boltSize = boltVar = nullptr;
    bool retry = frames++ % 120 == 0;   // do not search every frame
    if (!toolWrench || !guiText) { if (retry) findGlobals(); }
    if (!component && retry) findFsm();
    if (!component || !toolWrench || !guiText) return;

    void* fsm = api->invoke(getFsm, component, nullptr);
    if (!boltVar && fsm && retry) findBoltVar(fsm);

    static std::string lastText;   // what we last wrote into GUIinteraction
    static int hold;               // frames to keep the text after the bolt flickers away
    auto clearText = [&]() {
        if (lastText.empty()) return;
        if (getString(api->invoke(stringGet, guiText, nullptr)) == lastText) {
            void* a[] = { api->new_string("") };
            api->invoke(stringSet, guiText, a);
        }
        lastText.clear();
    };

    // empty state = FSM idle (wrench not in hand); PC used "State 1"/"State 2", mobile "Wait bolt"
    std::string state = getString(fsm ? api->invoke(activeState, fsm, nullptr) : nullptr);
    if (state.empty()) { clearText(); return; }

    static std::string lastState; static int logs;
    if (state != lastState && logs++ < 150) { lastState = state; api->log(("bolt sizes: FSM state = '" + state + "'").c_str()); }

    // Targeted = crosshair on a bolt (Bolt variable set) or the FSM is actively working a bolt.
    // The variable flickers, so keep the text for HOLD_FRAMES frames after the last hit.
    bool working = state == "Get Mouse scroll" || state == "Delay" || state == "State 1" || state == "State 2";
    bool hit = working || (boltVar ? boltTargeted() : true);
    static bool lastHit; if (hit != lastHit && logs++ < 150) { lastHit = hit; api->log(hit ? "bolt sizes: bolt targeted" : "bolt sizes: bolt lost"); }
    if (hit) hold = HOLD_FRAMES; else if (hold > 0) hold--;
    if (hold == 0) { clearText(); return; }

    int wrench = (int)lrintf(getFloat(toolWrench) * 10.f);
    float bs = getFloat(boltSize) * 10.f;
    if (wrench <= 0 || bs <= 0.f || bs == 6.5f) { clearText(); return; }
    int bolt = (int)lrintf(bs);
    if (wrench == bolt && mode != 3) { clearText(); return; }

    std::string text;
    const char* dir = wrench < bolt ? "Small" : "Big";
    if (mode == 3) text = wrench == bolt ? "Right wrench: " + std::to_string(bolt)
                                         : "Use wrench " + std::to_string(bolt);
    else if (mode == 0) text = "Size " + std::to_string(bolt);
    else if (mode == 1) text = std::string("Wrench Too ") + dir;
    else text = std::string("Wrench ") + (abs(wrench - bolt) <= 3 ? "Slightly" : "Way") + " Too " + dir;

    if (getString(api->invoke(stringGet, guiText, nullptr)) == text) { lastText = text; return; }
    void* a[] = { api->new_string(text.c_str()) };
    api->invoke(stringSet, guiText, a);
    lastText = text;
}
