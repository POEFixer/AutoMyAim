// UiText.h - Auto My Aim's text helpers over PluginI18n.h (included by
// PluginSDK.h): every text a user reads is a key of lang/en.json, looked up on
// the drawing thread. Numbers are formatted here, in code, into named TrF
// arguments; a translation is never a printf format.
#pragma once

#include "../../../../POEFixer/plugin_sdk/PluginSDK.h"

#include <sal.h>

#include <cstdarg>
#include <cstdio>
#include <string>

namespace AmaText {

namespace I18n = PluginSDK::I18n;

// printf for a TrF argument: Num("%.0f", cells). The format is code, never a translation.
inline std::string Num(_In_z_ _Printf_format_string_ const char* format, ...) {
    char buf[128];
    va_list args;
    va_start(args, format);
    std::vsnprintf(buf, sizeof(buf), format, args);
    va_end(args);
    return buf;
}

// A slider's display format from the text of `key`, whose placeholder {name}
// stands for the number ("{count} cells"): the text's own '%' are doubled first
// (ImGui reads the format as printf), then {name} becomes `conversion` ("%d"),
// so the slider shows the translation and Ctrl+click still edits the bare number.
inline std::string SliderFormat(const char* key, const char* name, const char* conversion) {
    const std::string text = I18n::Tr(key);
    std::string out;
    out.reserve(text.size() + 8);
    for (const char c : text) {
        out.push_back(c);
        if (c == '%') out.push_back('%');
    }
    const std::string token = std::string("{") + name + "}";
    const size_t at = out.find(token);
    if (at == std::string::npos) return conversion;
    out.replace(at, token.size(), conversion);
    return out;
}

}  // namespace AmaText
