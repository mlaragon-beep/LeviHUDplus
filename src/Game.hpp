#pragma once
#include <string>
#include <vector>

#include "Projection.hpp"
#include "Settings.hpp"
#include "pl/Logger.hpp"

namespace hp {

struct TagInfo {
  std::string name;
  Vec3 feet; // world position of the player's feet
};

// Snapshot captured on the game thread and handed to the overlay.
struct World {
  Vec3 camPos;
  float pitch = 0, yaw = 0;
  std::vector<TagInfo> players;
  int blockCount = -1;      // -1 = inventory bindings unavailable
  bool playersOk = false;   // player-list bindings available
  float tagHeight = 2.35f;  // tag anchor height above the feet
};

class Game {
public:
  static Game &get();

  // Resolves every symbol in `b`. Returns true if at least the tick hook + local
  // player accessors resolved. Logs each missing binding.
  bool resolve(const Bindings &b, pl::log::Logger &log);
  bool install();
  void uninstall();

  // Called from the hooks (game thread).
  void onTick(void *localPlayer);
  void onFrame();

  bool inventoryAvailable() const { return mInventoryOk; }
  bool playersAvailable() const { return mPlayersOk; }

private:
  void collect(bool full);
  bool queryTicking() const;

  Bindings mB;
  bool mCoreOk = false, mInventoryOk = false, mPlayersOk = false;
  bool mFrameHooked = false;

  void *mLocal = nullptr;
  long long mLastTickMs = 0;
  World mWorld;
};

} // namespace hp
