// ImGuiText.h - one Dear ImGui fix-up shared by Auto My Aim and Pick My Loot
// (the two copies are identical).
//
// A plugin compiles its own copy of Dear ImGui and draws into POEFixer's context.
// ImGui 1.93 fills the character table of its word wrapping only when a font atlas is
// built, which happens in POEFixer's copy and never in this one: without this call
// every wrapped text of the plugin breaks inside words. Idempotent and cheap, so it
// runs before each draw.
#pragma once

#include <imgui.h>
#include <imgui_internal.h>

namespace PfImGui {

inline void EnsureTextTables() { ImTextInitClassifiers(); }

}  // namespace PfImGui
