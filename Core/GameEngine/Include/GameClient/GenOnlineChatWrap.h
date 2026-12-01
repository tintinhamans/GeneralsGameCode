#pragma once

#include "Common/UnicodeString.h"
#include "GameClient/Color.h"

class GameWindow;

// The engine wraps list text only at spaces, so a word wider than the list column is cut into pieces that fit.
UnicodeString GenOnlineBreakLongWords(GameWindow *list, const UnicodeString &text);

// The prefix and the name take their own colours and the rest takes the colour the line is drawn with.
UnicodeString GenOnlineChatSpans(const UnicodeString &prefix, Color prefixColor, const UnicodeString &name, Color nameColor, const UnicodeString &rest);

// An in-game line reads "[scope] [name] message" and an empty scope leaves the tag out.
UnicodeString GenOnlineInGameChatLine(const UnicodeString &scope, Color scopeColor, const UnicodeString &name, Color nameColor, const UnicodeString &message);

// Strips span markers so text of a user cannot recolour a line.
UnicodeString GenOnlineStripSpans(const UnicodeString &text);
