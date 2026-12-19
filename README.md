# HUD Plus (LeviLauncher preloader mod)

* **Player Nametags** – username (+ distance) tag above other players.
* **Item Counter** – total blocks in your inventory. Move it by turning on
  *Edit position (drag)* in the Mod Menu and dragging it, or with the X/Y sliders.

## Build
Needs Android NDK r26+, CMake, Ninja, internet (preloader fetches its deps).

    ANDROID_NDK=/path/to/ndk ./build.sh /path/to/preloader-android-0.2.3

Copy `dist/HudPlus/` into the launcher's mods folder (arm64 only).
First launch creates `HudPlus/config/config.json` and `config/bindings.json`.

## IMPORTANT: bindings must match your Minecraft version
The preloader has no player/inventory API, so the mod calls game functions found by
symbol name or byte signature in `libminecraftpe.so`. Everything version-specific is
in `config/bindings.json` – **the defaults are unverified guesses**.
Check the log (tag "HUD Plus") for lines like `binding 'actorGetNameTag' not found`.
Missing player bindings = no tags; missing inventory bindings = counter shows `Blocks: ?`.
Find names with: `nm -D --defined-only libminecraftpe.so | c++filt | grep -i 'Actor::getNameTag'`
(if stripped, use a byte signature instead). `itemCountOffset` / `itemBlockOffset` are
ItemStack struct offsets and also vary by version.

## Tuning
* Tags drift sideways when turning -> adjust `yawOffsetDeg`; tags vertically off ->
  `positionIsEyeLevel` / `tagHeightAboveFeet`; scale off -> set the FOV slider to your game FOV.
* Nothing drawn / wrong place -> overlay coords may not be raw pixels: change `coordScale`
  in `config.json`. Colors are assumed ARGB.
* Set `frameFunction` in bindings (any per-frame game function) for smoother tags;
  otherwise they update at 20 Hz.
