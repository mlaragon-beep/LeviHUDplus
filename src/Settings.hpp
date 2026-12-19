#pragma once
#include <string>

namespace hp {

// User settings (config/config.json). Aggregate with a leading `version`.
struct Settings {
  int version = 1;

  bool nametagsEnabled = true;
  bool tagBackground = true;
  bool tagShowDistance = true;
  int tagMaxDistance = 64;
  int tagScalePct = 100;
  int fov = 70; // must match your in-game FOV for tags to line up

  bool counterEnabled = true;
  bool counterBackground = true;
  int counterScalePct = 100;
  float counterX = 0.02f; // top-left corner, fraction of screen width
  float counterY = 0.30f; // fraction of screen height
  bool editMode = false;  // drag the counter with your finger when true

  float coordScale = 1.0f; // multiplier if overlay coordinates are not raw pixels
  int screenW = 2400;      // fallback if the EGL surface size cannot be read
  int screenH = 1080;
};

// Version-specific game bindings (config/bindings.json).
// Each string is a mangled symbol exported by libminecraftpe.so OR a byte
// signature (e.g. "FD 7B ?? A9 ..."). Empty = feature unavailable.
// THE DEFAULTS ARE BEST GUESSES and must be verified for your Minecraft build.
struct Bindings {
  int version = 1;
  std::string module = "libminecraftpe.so";

  std::string tickFunction = "_ZN11LocalPlayer10normalTickEv";
  std::string frameFunction = ""; // optional per-frame hook (smoother nametags)

  std::string actorGetPosition = "_ZNK5Actor11getPositionEv";   // -> Vec3 const&
  std::string actorGetRotation = "_ZNK5Actor11getRotationEv";   // -> Vec2 const& {pitch,yaw}
  std::string actorGetNameTag = "_ZNK5Actor10getNameTagEv";     // -> std::string const&
  std::string actorGetLevel = "_ZNK5Actor8getLevelEv";           // -> Level&
  std::string levelForEachPlayer =
      "_ZN5Level13forEachPlayerENSt6__ndk18functionIFbR6PlayerEEE";

  std::string playerGetSupplies = "_ZN6Player11getSuppliesEv";            // -> PlayerInventory&
  std::string inventoryGetContainer = "_ZN15PlayerInventory12getContainerEv"; // -> Container&
  std::string containerGetItem = "_ZNK15SimpleContainer7getItemEi";       // (int) -> ItemStack const&

  int inventorySlots = 36;
  int itemCountOffset = 34;  // byte offset of the stack count inside ItemStack
  int itemBlockOffset = 24;  // offset of the Block* inside ItemStack; -1 = count every item

  bool positionIsEyeLevel = true; // Actor::getPosition() returns eye height for players
  float eyeHeight = 1.62f;
  float tagHeightAboveFeet = 2.35f;
  float yawOffsetDeg = 0.0f;      // tweak if tags drift left/right while turning
};

} // namespace hp
