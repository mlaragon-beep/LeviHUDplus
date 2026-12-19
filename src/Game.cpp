#include "Game.hpp"

#include <chrono>
#include <cstdint>
#include <functional>
#include <vector>

#include "Overlay.hpp"
#include "pl/memory/Hook.hpp"
#include "pl/memory/Signature.hpp"

namespace hp {
namespace {

struct Vec2 {
  float x, y;
};

using GetVec3Fn = const Vec3 *(*)(void *);
using GetVec2Fn = const Vec2 *(*)(void *);
using GetStrFn = const std::string *(*)(void *);
using GetPtrFn = void *(*)(void *);
using GetItemFn = void *(*)(void *, int);
using ForEachPlayerFn = void (*)(void *, std::function<bool(void *)>);

GetVec3Fn fGetPos;
GetVec2Fn fGetRot;
GetStrFn fGetName;
GetPtrFn fGetLevel, fGetSupplies, fGetContainer;
GetItemFn fGetItem;
ForEachPlayerFn fForEach;

void (*origTick)(void *) = nullptr;
void (*origFrame)(void *) = nullptr;
pl::memory::HookHandle gTickHook, gFrameHook;

void hookTick(void *self) {
  if (origTick)
    origTick(self);
  Game::get().onTick(self);
}

void hookFrame(void *self) {
  if (origFrame)
    origFrame(self);
  Game::get().onFrame();
}

long long nowMs() {
  using namespace std::chrono;
  return duration_cast<milliseconds>(steady_clock::now().time_since_epoch())
      .count();
}

template <typename Fn>
bool resolveBinding(Fn &out, const std::string &sym, const std::string &module,
          const char *name, pl::log::Logger &log) {
  out = nullptr;
  if (sym.empty()) {
    log.warn("binding '{}' is empty", name);
    return false;
  }
  const uintptr_t addr = pl::memory::resolveSignature(sym, module);
  if (!addr) {
    log.warn("binding '{}' not found ({})", name, sym);
    return false;
  }
  out = reinterpret_cast<Fn>(addr);
  return true;
}

} // namespace

Game &Game::get() {
  static Game g;
  return g;
}

bool Game::resolve(const Bindings &b, pl::log::Logger &log) {
  mB = b;
  const auto &m = b.module;

  bool pos = resolveBinding(fGetPos, b.actorGetPosition, m, "actorGetPosition", log);
  bool rot = resolveBinding(fGetRot, b.actorGetRotation, m, "actorGetRotation", log);
  mCoreOk = pos && rot;

  const bool name = resolveBinding(fGetName, b.actorGetNameTag, m, "actorGetNameTag", log);
  const bool lvl = resolveBinding(fGetLevel, b.actorGetLevel, m, "actorGetLevel", log);
  const bool each =
      resolveBinding(fForEach, b.levelForEachPlayer, m, "levelForEachPlayer", log);
  mPlayersOk = mCoreOk && name && lvl && each;

  const bool sup = resolveBinding(fGetSupplies, b.playerGetSupplies, m, "playerGetSupplies", log);
  const bool con =
      resolveBinding(fGetContainer, b.inventoryGetContainer, m, "inventoryGetContainer", log);
  const bool itm = resolveBinding(fGetItem, b.containerGetItem, m, "containerGetItem", log);
  mInventoryOk = sup && con && itm && b.inventorySlots > 0 &&
                 b.itemCountOffset >= 0;

  log.info("bindings: core={} players={} inventory={}", mCoreOk, mPlayersOk,
           mInventoryOk);
  return mCoreOk;
}

bool Game::install() {
  const auto &m = mB.module;
  const uintptr_t tick = pl::memory::resolveSignature(mB.tickFunction, m);
  if (!tick) {
    preloaderLogger.error("HudPlus: tick function not found ({})", mB.tickFunction);
    return false;
  }
  gTickHook = pl::memory::HookHandle(
      reinterpret_cast<pl::memory::FuncPtr>(tick),
      reinterpret_cast<pl::memory::FuncPtr>(&hookTick),
      reinterpret_cast<pl::memory::FuncPtr *>(&origTick));
  if (!gTickHook.installed())
    return false;

  mFrameHooked = false;
  if (!mB.frameFunction.empty()) {
    if (const uintptr_t frame = pl::memory::resolveSignature(mB.frameFunction, m)) {
      gFrameHook = pl::memory::HookHandle(
          reinterpret_cast<pl::memory::FuncPtr>(frame),
          reinterpret_cast<pl::memory::FuncPtr>(&hookFrame),
          reinterpret_cast<pl::memory::FuncPtr *>(&origFrame));
      mFrameHooked = gFrameHook.installed();
    }
  }
  return true;
}

void Game::uninstall() {
  gFrameHook.reset();
  gTickHook.reset();
  mLocal = nullptr;
  mWorld = World{};
}

bool Game::queryTicking() const {
  return mLocal && (nowMs() - mLastTickMs) < 500;
}

void Game::onTick(void *localPlayer) {
  if (!mCoreOk || !localPlayer)
    return;
  mLocal = localPlayer;
  mLastTickMs = nowMs();
  collect(true);
}

void Game::onFrame() {
  // Only refresh the camera; skip if the world isn't ticking (left the world).
  if (mCoreOk && queryTicking())
    collect(false);
}

void Game::collect(bool full) {
  World w = mWorld;

  const Vec3 *p = fGetPos(mLocal);
  const Vec2 *r = fGetRot(mLocal);
  if (!p || !r)
    return;
  w.camPos = *p;
  if (!mB.positionIsEyeLevel)
    w.camPos.y += mB.eyeHeight;
  w.tagHeight = mB.tagHeightAboveFeet;
  w.pitch = r->x;
  w.yaw = r->y + mB.yawOffsetDeg;

  if (full) {
    w.playersOk = mPlayersOk;
    w.players.clear();
    if (mPlayersOk) {
      if (void *level = fGetLevel(mLocal)) {
        void *local = mLocal;
        const float eye = mB.positionIsEyeLevel ? mB.eyeHeight : 0.f;
        fForEach(level, [&](void *other) -> bool {
          if (!other || other == local)
            return true;
          const Vec3 *op = fGetPos(other);
          const std::string *nm = fGetName(other);
          if (op && nm && !nm->empty())
            w.players.push_back({*nm, {op->x, op->y - eye, op->z}});
          return true;
        });
      }
    }

    w.blockCount = -1;
    if (mInventoryOk) {
      void *sup = fGetSupplies(mLocal);
      void *con = sup ? fGetContainer(sup) : nullptr;
      if (con) {
        int total = 0;
        for (int i = 0; i < mB.inventorySlots; ++i) {
          auto *st = static_cast<uint8_t *>(fGetItem(con, i));
          if (!st)
            continue;
          const int count = st[mB.itemCountOffset];
          if (count <= 0)
            continue;
          if (mB.itemBlockOffset < 0 ||
              *reinterpret_cast<void **>(st + mB.itemBlockOffset) != nullptr)
            total += count;
        }
        w.blockCount = total;
      }
    }
  }

  mWorld = w;
  Overlay::get().update(mWorld);
}

} // namespace hp
