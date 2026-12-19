# GGLoader v3.0

Native mod loader for My Summer Car (Android, IL2CPP).

## Menu
The **Mods** button appears on the game pause screen (and in the main menu). Tabs:
* **Mods**: switch mods on/off (state is remembered). `.dll` PC mods are listed as `PC` and cannot be enabled.
* **Settings**: loader options (animations, dim, FPS counter, button position, interface size) and the options mods register.
* **Log**: last lines of `ggloader.log`, tap to refresh.

Settings are stored in `mods/ggloader.cfg`, disabled mods in `mods/ggloader_state.txt`.

## Mod settings API
Call in `mod_init`; the loader shows them in **Settings** and saves them:

```cpp
int mode = api->setting_choice("mymod", "mode", "Display mode", "Off|Simple|Detailed", 1);
int on   = api->setting_toggle("mymod", "enabled", "Enable feature", 1);
// later, e.g. every 20 frames in mod_update:
int cur = api->setting_get("mymod", "mode");   // -1 if unknown
```

The new fields are appended to `ModApi`, so mods built against an older header keep working
with the new loader. Build mods that use the settings API together with this loader version.
