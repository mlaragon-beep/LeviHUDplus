#pragma once
#include <functional>
#include <mutex>
#include <string>

#include "Game.hpp"
#include "Settings.hpp"
#include "pl/Input.hpp"

namespace hp {

class Overlay {
public:
  static Overlay &get();

  void init(Settings initial, std::function<void(const Settings &)> save);
  Settings settings() const;
  void modify(const std::function<void(Settings &)> &fn, bool persist);

  void setNametagsActive(bool on);
  void setCounterActive(bool on);
  void clear();

  // Game thread: rebuilds and submits draw commands.
  void update(const World &w);
  // UI thread: finger-drag for the item counter while edit mode is on.
  bool onTouch(const pl::input::TouchEvent &e);

private:
  struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
  };

  void screenSize(const Settings &s, float &w, float &h);

  mutable std::mutex mMutex;
  Settings mSettings;
  std::function<void(const Settings &)> mSave;

  bool mTagsActive = true, mCounterActive = true;
  float mScreenW = 0, mScreenH = 0;
  Rect mCounterRect;
  bool mDragging = false;
  float mGrabDx = 0, mGrabDy = 0;
};

} // namespace hp
