// DynamicFPS for LeviLamina - client command and hotkey parsing (no LeviLamina dependency).

#pragma once

#include <string>
#include <string_view>

namespace dfps {

enum class CommandKind {
    NotOurs,
    Status,
    On,
    Off,
    Toggle,
    Reload,
    Help,
    Invalid,
};

struct ParsedCommand {
    CommandKind kind = CommandKind::NotOurs;
    std::string error;
};

// Accepts "/dynamicfps ...", "/dfps ...", and the same with a leading '.' (chat).
ParsedCommand parseCommand(std::string_view text);

struct Hotkey {
    int  vk    = 0; // Windows virtual-key code; 0 = unbound.
    bool ctrl  = false;
    bool shift = false;
    bool alt   = false;
    bool valid = true; // false when the text could not be parsed.
};

// "none" / "" -> unbound. Otherwise modifiers joined by '+': "Ctrl+Shift+F12", "Alt+D", "F8".
Hotkey parseHotkey(std::string_view text);

} // namespace dfps
