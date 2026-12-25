// GameGates.h - game-state checks shared by Auto My Aim and Pick My Loot (the
// two copies are identical).
#pragma once

#include "../../../../POEFixer/plugin_sdk/PluginSDK.h"

#include <string>

namespace PfGates {

// What stops a frame tick before it looks at any target, in the order the
// status names it. With the POEFixer menu in front the reason is the menu, not
// "waiting for the game".
enum class TickStop { None, NotInGame, MenuOpen, HostBusy };

struct TickFacts {
    bool gameFront = false;     // the game window itself is in front (PfInput::FrontWindow)
    bool programFront = false;  // a window of POEFixer's process is (PfInput::FrontWindow)
    bool hostFront = false;     // Game.IsForeground(): the game, or POEFixer's menu or overlay
    bool inGame = false;
    bool menuOpen = false;      // the POEFixer menu is shown
    bool hostBusy = false;      // POEFixer drives the game's input (trade, stash trip, crafting)

    // The player is playing: the game is in front, or POEFixer's overlay over it,
    // which keeps the focus after a click on it or in the menu and lets the mouse
    // through to the game. hostFront is up to 100 ms old, so it never vouches for a
    // window of another program, and it is false for a file dialog of POEFixer.
    bool Playing() const { return gameFront || (programFront && hostFront); }
};

inline TickStop DecideTick(const TickFacts& f) {
    if (!f.inGame || (!f.gameFront && !f.programFront)) return TickStop::NotInGame;
    if (f.menuOpen) return TickStop::MenuOpen;
    if (!f.Playing()) return TickStop::NotInGame;
    if (f.hostBusy) return TickStop::HostBusy;
    return TickStop::None;
}

// Grid cells -> world units (TileToWorld 250 / TileToGrid 23).
inline constexpr float kGridToWorld = 250.0f / 23.0f;

inline bool IsServerModEntity(const std::wstring& path) {
    static constexpr wchar_t kPrefix[] = L"Metadata/Monsters/MonsterMods/";
    constexpr size_t n = sizeof(kPrefix) / sizeof(kPrefix[0]) - 1;
    return path.size() >= n && path.compare(0, n, kPrefix) == 0;
}

// A living hostile monster that can be fought. "Useless" is the host's state for
// helper entities; a MonsterMods path is a server-side carrier of monster modifiers.
inline bool IsHostileMonster(const PluginSDK::Entity& e) {
    if (!e.IsValid) return false;
    if (e.EntityType != PluginSDK::EntityType::Monster) return false;
    if (e.CurrentHP <= 0) return false;
    if (e.EntityState == PluginSDK::EntityState::MonsterFriendly) return false;
    if (e.EntityState == PluginSDK::EntityState::PinnacleBossHidden) return false;
    if (e.EntityState == PluginSDK::EntityState::Useless) return false;
    if (IsServerModEntity(e.Path)) return false;
    return true;
}

inline bool PlayerDead(const PluginSDK::Snapshot& snap) {
    if (snap.Player.IsValid && snap.Player.MaxHP > 0 && snap.Player.CurrentHP <= 0) return true;
    return snap.Vitals.IsValid && snap.Vitals.MaxHP > 0 && snap.Vitals.CurrentHP <= 0;
}

// An item panel (inventory, stash, vendor, ...) is open: a visible item grid of at
// least 40 cells. Copies the host's inventories with their items, so never on the
// render thread. The host refreshes that listing only when a scan is requested:
// call it through the PanelGate (PanelGate.h).
inline bool AnyItemPanelOpen(const PluginSDK::Context* ctx) {
    if (!ctx) return false;
    for (const auto& inv : ctx->Inventory.GetAll()) {
        if (!inv.Grid.Valid) continue;
        if (inv.TotalBoxesX <= 0 || inv.TotalBoxesY <= 0) continue;
        if (inv.TotalBoxesX * inv.TotalBoxesY < 40) continue;
        return true;
    }
    return false;
}

}  // namespace PfGates
