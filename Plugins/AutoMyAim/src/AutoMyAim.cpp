// AutoMyAim.cpp - lifecycle and the per-frame aim tick.
//
// Auto My Aim, originally created by Omer Faruk ARPA
// (https://github.com/omrfarukarpa/poefixer-automyaim), maintained by POEFixer.
// Licensed under the GNU General Public License v3.0 (see LICENSE).
//
// Texts follow the program language (PluginI18n.h): lang/<code>.json next to the
// DLL, English compiled in; after editing lang/en.json run python
// tools/plugin_i18n/gen.py Plugins/AutoMyAim.
#include "../../../POEFixer/plugin_sdk/PluginSDK.h"
#include "lang_en.generated.h"   // once per DLL, after PluginSDK.h

#include "AutoMyAimPlugin.h"

#include "common/GameGates.h"
#include "input/Win32Input.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <string>

namespace {
namespace I18n = PluginSDK::I18n;
unsigned long long NowMs() { return ::GetTickCount64(); }
}  // namespace

const char* AutoMyAimPlugin::GetName() const { return PluginSDK_GetInfo()->name; }

bool AutoMyAimPlugin::WantsOverlay() const {
    return m_settings.showOverlay || m_settings.showRangeCircle || m_settings.debugShowTarget;
}

const char* AutoMyAimPlugin::StateText(State s) {
    switch (s) {
        case State::Off:       return I18n::Tr("state_idle");
        case State::Binding:   return I18n::Tr("state_binding");
        case State::NotInGame: return I18n::Tr("state_not_in_game");
        case State::MenuOpen:  return I18n::Tr("state_menu_open");
        case State::HostBusy:  return I18n::Tr("state_paused_host");
        case State::PanelOpen: return I18n::Tr("state_panel_open");
        case State::GamePaused: return I18n::Tr("state_paused_game");
        case State::TreeOpen:  return I18n::Tr("state_paused_tree");
        case State::Picking:   return I18n::Tr("state_picking");
        case State::Dead:      return I18n::Tr("state_dead");
        case State::NoTarget:  return I18n::Tr("state_no_target");
        case State::Aiming:    return I18n::Tr("state_aiming");
    }
    return "";
}

void AutoMyAimPlugin::EnsureLoaded() {
    if (m_loaded) return;
    const std::filesystem::path dir = DirectoryPath();
    if (dir.empty()) return;
    const PfIo::LoadStatus st = m_settings.Load(dir);
    m_saveGuard.OnLoad(st, NowMs());
    if (st == PfIo::LoadStatus::Corrupt)
        ctx()->Log.Warn("Auto My Aim: config/settings.json is not valid JSON - kept as settings.json.corrupt; "
                        "running on defaults, nothing is saved until a setting is changed");
    else if (st == PfIo::LoadStatus::Unreadable)
        ctx()->Log.Warn("Auto My Aim: config/settings.json exists but could not be read - running on defaults "
                        "without overwriting it; it is read again every second");
    m_loaded = true;
}

void AutoMyAimPlugin::MarkDirty() {
    m_save.OnChange(NowMs());
    m_saveGuard.OnUserChange();
    PushSettings();
}

void AutoMyAimPlugin::PushSettings() {
    m_worker.SetSettings(std::make_shared<const AutoMyAimConfig::Settings>(m_settings));
}

void AutoMyAimPlugin::OnKeyBound(int vk) {
    m_waitReleaseVk = vk;
    MarkDirty();
}

void AutoMyAimPlugin::OnEnable(bool) {
    if (!HostCompatible()) {
        ctx()->Log.Error("Auto My Aim: this POEFixer version is not compatible with the plugin - disabled");
        return;
    }
    if (ctx()->ImGuiContext) ImGui::SetCurrentContext(static_cast<ImGuiContext*>(ctx()->ImGuiContext));
    EnsureLoaded();
    m_rng = static_cast<uint32_t>(NowMs()) | 1u;
    m_state = State::Off;
    m_toggled = false;
    m_togglePrev = true;  // a key still held at enable time must not toggle
    m_hasTarget = false;
    m_areaCounter = ctx()->Game.GetAreaChangeCounter();
    m_lastAction = 0;
    m_jitterTarget = 0;
    m_frame.reset();
    m_debugSeq = 0;
    PushSettings();
    m_worker.Start();

    auto& events = const_cast<PluginSDK::EventsService&>(ctx()->Events);
    if (!m_frameTok.Valid()) m_frameTok = events.OnFrame([this] {
        try {
            FrameTick();
        } catch (...) {
            SetIdle(State::Off);
        }
    });
    m_enabled = true;
    ctx()->Log.Info("Auto My Aim enabled");
}

void AutoMyAimPlugin::OnDisable() {
    auto& events = const_cast<PluginSDK::EventsService&>(ctx()->Events);
    if (m_frameTok.Valid()) events.Unsubscribe(m_frameTok);
    m_frameTok = {};
    m_worker.Stop();  // joined: no host call from the worker after this
    m_enabled = false;
    m_hasTarget = false;
    m_toggled = false;
    m_state = State::Off;
    m_frame.reset();
    SaveSettings();
    ctx()->Log.Info("Auto My Aim disabled");
}

void AutoMyAimPlugin::SaveSettings() {
    if (!m_loaded) return;
    const std::filesystem::path dir = DirectoryPath();
    const PfIo::SaveReport report =
        PfIo::SaveSettingsFile(m_settings, dir, AutoMyAimConfig::Settings::SettingsPath(dir), m_saveGuard, m_save, NowMs());
    if (report.adopted) {
        PushSettings();
        ctx()->Log.Info("Auto My Aim: config/settings.json could be read now - its settings are in use");
    }
    if (report.corrupt)
        ctx()->Log.Warn("Auto My Aim: config/settings.json is not valid JSON - kept as settings.json.corrupt");
    if (report.movedAside)
        ctx()->Log.Warn("Auto My Aim: config/settings.json still cannot be read - kept as settings.json.unreadable, the "
                        "settings changed meanwhile are saved in a new file");
    if (report.writeFailed)
        ctx()->Log.Warn(("Auto My Aim: config/settings.json could not be written (Windows error " +
                         std::to_string(report.error) + ") - the settings stay in use, the file is tried again").c_str());
}

void AutoMyAimPlugin::SetIdle(State s) {
    m_state = s;
    m_hasTarget = false;
}

float AutoMyAimPlugin::Rnd01() {
    m_rng ^= m_rng << 13;
    m_rng ^= m_rng >> 17;
    m_rng ^= m_rng << 5;
    return static_cast<float>(m_rng) / static_cast<float>(0xFFFFFFFFu);
}

const AutoMyAim::AimFrame* AutoMyAimPlugin::FreshFrame() const {
    if (!m_frame) return nullptr;
    return PfGates::AgeMs(m_frame->timeMs, AutoMyAim::SteadyMs()) > 1000 ? nullptr : m_frame.get();
}

// Render thread, every frame. The expensive game reads (inventory listing, monster
// snapshot, terrain, buffs) happen on the worker (game/AimWorker.h); this only reads
// keys and cheap host scalars, re-projects the target the worker chose (the camera
// moved since its snapshot) and sends the cursor move.
void AutoMyAimPlugin::FrameTick() {
    if (!HostCompatible()) return;
    if (m_saveGuard.RetryDue(NowMs())) SaveSettings();
    const unsigned long long now = AutoMyAim::SteadyMs();  // the worker's clock
    if (m_waitReleaseVk != 0 && !PfInput::IsKeyDown(m_waitReleaseVk)) m_waitReleaseVk = 0;
    const bool keyJustBound = m_waitReleaseVk != 0;

    const HWND game = ctx()->Game.GetGameWindow();
    const PfInput::Front front = PfInput::FrontWindow(game);
    PfGates::TickFacts facts;
    facts.gameFront = front == PfInput::Front::Game;
    facts.programFront = front == PfInput::Front::Program;
    facts.hostFront = facts.programFront && ctx()->Game.IsForeground();
    facts.inGame = ctx()->Game.IsInGame();
    facts.menuOpen = ctx()->Game.IsMenuVisible();
    facts.hostBusy = ctx()->Game.IsHostAutomationActive();
    const PfGates::TickStop stop = PfGates::DecideTick(facts);

    // Toggle on the press itself, never for a just-bound key that is still held, nor
    // while the POEFixer menu (where keys are bound) or another window has the
    // keyboard: a key held on the way back to the game does not toggle.
    const bool toggleDown = PfInput::IsKeyDown(m_settings.toggleKey);
    if (toggleDown && !m_togglePrev && facts.Playing() && !facts.menuOpen && !keyJustBound) m_toggled = !m_toggled;
    m_togglePrev = toggleDown;

    const bool held = front != PfInput::Front::Other && PfInput::IsKeyDown(m_settings.aimKey);
    m_worker.Heartbeat(stop == PfGates::TickStop::None, !keyJustBound && (m_toggled || held));

    if (keyJustBound) { SetIdle(State::Binding); return; }
    if (!m_toggled && !held) { SetIdle(State::Off); return; }
    switch (stop) {
        case PfGates::TickStop::NotInGame: SetIdle(State::NotInGame); return;
        case PfGates::TickStop::MenuOpen:  SetIdle(State::MenuOpen); return;
        case PfGates::TickStop::HostBusy:  SetIdle(State::HostBusy); return;
        case PfGates::TickStop::None:      break;
    }

    const unsigned long long interval = static_cast<unsigned long long>(
        std::max(m_settings.actionIntervalMs, AutoMyAimConfig::kActionIntervalMinMs));
    if (now - m_lastAction < interval) return;
    m_lastAction = now;

    if (m_settings.pauseWhilePicking && m_pickBusy.IsBusy()) { SetIdle(State::Picking); return; }
    // Fail safe: an unread or stale listing counts as open (common/PanelGate.h).
    if (m_settings.gatePanelOpen && m_worker.PanelOpen(now)) { SetIdle(State::PanelOpen); return; }

    const std::shared_ptr<const AutoMyAim::AimFrame> frame = m_worker.Latest();
    const unsigned long long maxAge = std::max(kFrameMaxAgeMs, interval * 4);
    if (!frame || PfGates::AgeMs(frame->timeMs, now) > maxAge) {
        // No fresh pass yet (the key was just pressed or the worker is behind).
        SetIdle(State::NoTarget);
        return;
    }
    m_frame = frame;
    if (frame->seq != m_debugSeq) {
        m_debugSeq = frame->seq;
        if (frame->debug.valid) m_targetDebug = frame->debug;
    }
    // A frame from the area the player just left: wait for the next pass.
    if (ctx()->Game.GetAreaChangeCounter() != frame->areaCounter) { SetIdle(State::NoTarget); return; }
    if (frame->areaCounter != m_areaCounter) {
        m_areaCounter = frame->areaCounter;
        m_jitterTarget = 0;
    }
    switch (frame->result) {
        case AutoMyAim::AimFrame::Result::NotInGame: SetIdle(State::NotInGame); return;
        case AutoMyAim::AimFrame::Result::Paused:    SetIdle(State::GamePaused); return;
        case AutoMyAim::AimFrame::Result::TreeOpen:  SetIdle(State::TreeOpen); return;
        case AutoMyAim::AimFrame::Result::Dead:      SetIdle(State::Dead); return;
        case AutoMyAim::AimFrame::Result::NoTarget:  SetIdle(State::NoTarget); return;
        case AutoMyAim::AimFrame::Result::Aiming:    break;
    }

    const PluginSDK::ScreenSize disp = ctx()->Game.GetScreenSize();
    if (disp.Width < 16.f || disp.Height < 16.f) { SetIdle(State::NotInGame); return; }
    AutoMyAim::Target target = frame->target;
    float sx = 0.f, sy = 0.f;
    if (!ctx()->Render.WorldToScreen(target.worldX, target.worldY, target.worldZ, sx, sy) ||
        sx < 0.f || sy < 0.f || sx >= disp.Width || sy >= disp.Height) {
        SetIdle(State::NoTarget);  // left the screen since the worker's snapshot
        return;
    }
    target.screenX = sx;
    target.screenY = sy;
    float ax = sx, ay = sy;

    if (m_settings.confineToCircle && frame->havePlayer) {
        float psx = 0.f, psy = 0.f;
        if (ctx()->Render.WorldToScreen(frame->playerWX, frame->playerWY, frame->playerWZ, psx, psy)) {
            const float ddx = ax - psx, ddy = ay - psy;
            const float d = std::sqrt(ddx * ddx + ddy * ddy);
            const float r = static_cast<float>(m_settings.circleRadius);
            if (d > r && d > 0.f) {
                ax = psx + ddx / d * r;
                ay = psy + ddy / d * r;
            }
        }
    }

    // The random offset is chosen per target (and renewed every 300 ms), so the
    // cursor rests near the monster instead of shaking around it every frame.
    if (m_settings.randomize && m_settings.randomizeRadius > 0) {
        if (target.id != m_jitterTarget || now - m_jitterAt >= 300) {
            m_jitterTarget = target.id;
            m_jitterAt = now;
            const float ang = Rnd01() * 6.2831853f;
            const float rad = std::sqrt(Rnd01()) * static_cast<float>(m_settings.randomizeRadius);
            m_jitterX = std::cos(ang) * rad;
            m_jitterY = std::sin(ang) * rad;
        }
        ax += m_jitterX;
        ay += m_jitterY;
    }

    const float margin = 4.f;
    ax = std::clamp(ax, margin, disp.Width - margin);
    ay = std::clamp(ay, margin, disp.Height - margin);

    PfInput::MoveCursorClient(game, static_cast<int>(std::lround(ax)), static_cast<int>(std::lround(ay)));
    m_curTarget = target;
    m_hasTarget = true;
    m_state = State::Aiming;
}

extern "C" PLUGIN_API PluginSDK::Plugin* CreatePlugin() { return new AutoMyAimPlugin(); }
extern "C" PLUGIN_API void DestroyPlugin(PluginSDK::Plugin* p) { delete p; }

// Plugin info: the host checks it before CreatePlugin; the publish tool reads it.
POEFIXER_PLUGIN_INFO(
    "AutoMyAim",
    "Auto My Aim",
    "1.1.5",
    "Omer Faruk ARPA, POEFixer",
    "Moves the cursor onto the best monster near you while you hold a key or after a toggle, so skills cast at it; line of sight, rarity and life priority.")
