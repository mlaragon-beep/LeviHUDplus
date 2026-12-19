#include "Overlay.hpp"

#include <EGL/egl.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "pl/ModMenu.hpp"

namespace hp {
namespace {

constexpr const char *kTagModule = "hudplus.nametags";
constexpr const char *kCounterModule = "hudplus.itemcounter";

constexpr uint32_t kWhite = 0xFFFFFFFF;
constexpr uint32_t kBg = 0x99000000;
constexpr uint32_t kAccent = 0xFF55FF55;

using pl::modmenu::DrawCommand;
using pl::modmenu::DrawCommandType;

size_t utf8Length(const std::string &s) {
  size_t n = 0;
  for (unsigned char c : s)
    if ((c & 0xC0) != 0x80)
      ++n;
  return n;
}

// Rough text width; the overlay font metrics aren't exposed to mods.
float textWidth(const std::string &s, float size) {
  return static_cast<float>(utf8Length(s)) * size * 0.52f;
}

DrawCommand rectFilled(float x, float y, float w, float h, uint32_t c) {
  DrawCommand d;
  d.type = DrawCommandType::RectFilled;
  d.x = x;
  d.y = y;
  d.w = w;
  d.h = h;
  d.color = c;
  return d;
}

DrawCommand rectOutline(float x, float y, float w, float h, uint32_t c) {
  DrawCommand d = rectFilled(x, y, w, h, c);
  d.type = DrawCommandType::Rect;
  return d;
}

DrawCommand text(float x, float y, float size, uint32_t c, std::string t) {
  DrawCommand d;
  d.type = DrawCommandType::Text;
  d.x = x;
  d.y = y;
  d.size = size;
  d.color = c;
  d.text = std::move(t);
  return d;
}

} // namespace

Overlay &Overlay::get() {
  static Overlay o;
  return o;
}

void Overlay::init(Settings initial, std::function<void(const Settings &)> save) {
  std::lock_guard lk(mMutex);
  mSettings = std::move(initial);
  mSave = std::move(save);
}

Settings Overlay::settings() const {
  std::lock_guard lk(mMutex);
  return mSettings;
}

void Overlay::modify(const std::function<void(Settings &)> &fn, bool persist) {
  Settings copy;
  {
    std::lock_guard lk(mMutex);
    fn(mSettings);
    copy = mSettings;
  }
  if (persist && mSave)
    mSave(copy);
}

void Overlay::setNametagsActive(bool on) {
  std::lock_guard lk(mMutex);
  mTagsActive = on;
}

void Overlay::setCounterActive(bool on) {
  std::lock_guard lk(mMutex);
  mCounterActive = on;
}

void Overlay::clear() {
  pl::modmenu::submitDrawCommands(kTagModule, {});
  pl::modmenu::submitDrawCommands(kCounterModule, {});
}

void Overlay::screenSize(const Settings &s, float &w, float &h) {
  EGLint ew = 0, eh = 0;
  const EGLDisplay d = eglGetCurrentDisplay();
  const EGLSurface surf = eglGetCurrentSurface(EGL_DRAW);
  if (d != EGL_NO_DISPLAY && surf != EGL_NO_SURFACE &&
      eglQuerySurface(d, surf, EGL_WIDTH, &ew) &&
      eglQuerySurface(d, surf, EGL_HEIGHT, &eh) && ew > 0 && eh > 0) {
    mScreenW = static_cast<float>(ew);
    mScreenH = static_cast<float>(eh);
  }
  w = mScreenW > 0 ? mScreenW : static_cast<float>(s.screenW);
  h = mScreenH > 0 ? mScreenH : static_cast<float>(s.screenH);
}

void Overlay::update(const World &world) {
  Settings s;
  bool tagsOn, counterOn;
  {
    std::lock_guard lk(mMutex);
    s = mSettings;
    tagsOn = mTagsActive;
    counterOn = mCounterActive;
  }
  float W, H;
  screenSize(s, W, H);
  const float k = s.coordScale > 0 ? s.coordScale : 1.f;

  // ---- Nametags ----
  std::vector<DrawCommand> tags;
  if (tagsOn && s.nametagsEnabled && world.playersOk) {
    for (const auto &p : world.players) {
      const float dx = p.feet.x - world.camPos.x;
      const float dy = p.feet.y - world.camPos.y;
      const float dz = p.feet.z - world.camPos.z;
      const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
      if (dist > static_cast<float>(s.tagMaxDistance))
        continue;

      Vec3 anchor = p.feet;
      anchor.y += world.tagHeight;
      ScreenPoint sp;
      if (!worldToScreen(anchor, world.camPos, world.pitch, world.yaw,
                         static_cast<float>(s.fov), W, H, sp))
        continue;

      const float shrink = std::clamp(14.f / std::max(dist, 1.f), 0.55f, 1.3f);
      const float size = 22.f * (s.tagScalePct / 100.f) * shrink * k;
      std::string label = p.name;
      if (s.tagShowDistance)
        label += "  " + std::to_string(static_cast<int>(dist + 0.5f)) + "m";

      const float tw = textWidth(label, size);
      const float pad = size * 0.3f;
      const float x = sp.x * k - tw * 0.5f;
      const float y = sp.y * k - size;
      if (s.tagBackground)
        tags.push_back(rectFilled(x - pad, y - pad * 0.5f, tw + pad * 2,
                                  size + pad, kBg));
      tags.push_back(text(x, y, size, kWhite, std::move(label)));
    }
  }
  pl::modmenu::submitDrawCommands(kTagModule, tags);

  // ---- Item counter ----
  std::vector<DrawCommand> counter;
  if (counterOn && s.counterEnabled) {
    const float size = 26.f * (s.counterScalePct / 100.f) * k;
    std::string label =
        world.blockCount >= 0 ? "Blocks: " + std::to_string(world.blockCount)
                              : std::string("Blocks: ?");
    const float tw = textWidth(label, size);
    const float pad = size * 0.4f;
    const float bw = tw + pad * 2, bh = size + pad * 2;
    const float bx = std::clamp(s.counterX * W * k, 0.f, std::max(0.f, W * k - bw));
    const float by = std::clamp(s.counterY * H * k, 0.f, std::max(0.f, H * k - bh));
    {
      std::lock_guard lk(mMutex);
      mCounterRect = {bx / k, by / k, bw / k, bh / k};
    }
    if (s.counterBackground || s.editMode)
      counter.push_back(rectFilled(bx, by, bw, bh, kBg));
    if (s.editMode)
      counter.push_back(rectOutline(bx, by, bw, bh, kAccent));
    counter.push_back(text(bx + pad, by + pad, size,
                           world.blockCount >= 0 ? kWhite : 0xFFFFAA55,
                           std::move(label)));
  }
  pl::modmenu::submitDrawCommands(kCounterModule, counter);
}

bool Overlay::onTouch(const pl::input::TouchEvent &e) {
  const int action = e.action & 0xFF;
  Settings s;
  Rect r;
  float W, H;
  {
    std::lock_guard lk(mMutex);
    if (!mSettings.editMode || !mCounterActive || !mSettings.counterEnabled) {
      mDragging = false;
      return false;
    }
    s = mSettings;
    r = mCounterRect;
    W = mScreenW > 0 ? mScreenW : static_cast<float>(s.screenW);
    H = mScreenH > 0 ? mScreenH : static_cast<float>(s.screenH);
  }

  if (action == 0 /*DOWN*/) {
    const bool hit = e.x >= r.x && e.x <= r.x + r.w && e.y >= r.y && e.y <= r.y + r.h;
    if (!hit)
      return false;
    std::lock_guard lk(mMutex);
    mDragging = true;
    mGrabDx = e.x - r.x;
    mGrabDy = e.y - r.y;
    return true;
  }

  bool dragging;
  float gx, gy;
  {
    std::lock_guard lk(mMutex);
    dragging = mDragging;
    gx = mGrabDx;
    gy = mGrabDy;
  }
  if (!dragging)
    return false;

  if (action == 2 /*MOVE*/) {
    const float nx = std::clamp((e.x - gx) / W, 0.f, 0.98f);
    const float ny = std::clamp((e.y - gy) / H, 0.f, 0.98f);
    modify([&](Settings &st) { st.counterX = nx; st.counterY = ny; }, false);
    return true;
  }
  if (action == 1 /*UP*/ || action == 3 /*CANCEL*/) {
    {
      std::lock_guard lk(mMutex);
      mDragging = false;
    }
    modify([](Settings &) {}, true); // persist final position
    return true;
  }
  return true;
}

} // namespace hp
