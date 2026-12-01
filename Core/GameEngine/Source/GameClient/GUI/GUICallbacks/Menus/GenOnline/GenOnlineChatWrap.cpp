#include "PreRTS.h"

#include "GameClient/GenOnlineChatWrap.h"

#include "GameClient/Gadget.h"
#include "GameClient/GadgetListBox.h"
#include "GameClient/GameWindow.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/DisplayString.h"
#include "GameClient/DisplayStringManager.h"
#include "WW3D2/render2dsentence.h"

namespace
{

void appendSpanColor(UnicodeString &line, Color color)
{
	UnsignedByte r, g, b, a;
	GameGetColorComponents(color, &r, &g, &b, &a);
	line.concat((WideChar)SENTENCE_SPAN_COLOR);
	line.concat((WideChar)(SENTENCE_SPAN_CHANNEL + r));
	line.concat((WideChar)(SENTENCE_SPAN_CHANNEL + g));
	line.concat((WideChar)(SENTENCE_SPAN_CHANNEL + b));
}

Bool isBreakChar(WideChar c)
{
	return c == L' ' || c == L'\t' || c == L'\n' || c == L'\r';
}

// GameWindowManager::winGetTextSize is an empty stub that reports 0, so the width comes from a display string.
Int textWidth(DisplayString *measure, const UnicodeString &text)
{
	Int width = 0;
	measure->setText(text);
	measure->getSize(&width, nullptr);
	return width;
}

}

UnicodeString GenOnlineBreakLongWords(GameWindow *list, const UnicodeString &text)
{
	ListboxData *data = list != nullptr ? (ListboxData *)list->winGetUserData() : nullptr;
	if (data == nullptr || data->columns < 1)
	{
		return text;
	}

	const Int limit = data->columnWidth[0] - GameWindowManager::winScaleLayoutSize(TEXT_WIDTH_OFFSET) - GameWindowManager::winScaleLayoutSize(2);
	if (limit <= 0)
	{
		return text;
	}

	DisplayString *measure = TheDisplayStringManager->newDisplayString();
	measure->setFont(list->winGetFont());
	UnicodeString result;
	UnicodeString piece;
	const Int length = text.getLength();
	Int i = 0;
	while (i < length)
	{
		if (isBreakChar(text.getCharAt(i)))
		{
			result.concat(text.getCharAt(i));
			++i;
			continue;
		}

		Int end = i;
		while (end < length && !isBreakChar(text.getCharAt(end)))
		{
			++end;
		}

		piece.clear();
		for (Int j = i; j < end; ++j)
		{
			// A span marker is never split.
			const Int span = Sentence_Span_Length(text.str() + j);
			if (span > 0)
			{
				for (Int k = 0; k < span; ++k)
				{
					piece.concat(text.getCharAt(j + k));
				}
				j += span - 1;
				continue;
			}
			piece.concat(text.getCharAt(j));
			if (piece.getLength() > 1 && textWidth(measure, piece) > limit)
			{
				piece.removeLastChar();
				result.concat(piece);
				result.concat(L' ');
				piece.clear();
				piece.concat(text.getCharAt(j));
			}
		}
		result.concat(piece);
		i = end;
	}
	TheDisplayStringManager->freeDisplayString(measure);
	return result;
}

UnicodeString GenOnlineStripSpans(const UnicodeString &text)
{
	UnicodeString result;
	for (Int i = 0; i < text.getLength(); ++i)
	{
		const WideChar c = text.getCharAt(i);
		if (c != SENTENCE_SPAN_COLOR && c != SENTENCE_SPAN_RESET)
		{
			result.concat(c);
		}
	}
	return result;
}

UnicodeString GenOnlineChatSpans(const UnicodeString &prefix, Color prefixColor, const UnicodeString &name, Color nameColor, const UnicodeString &rest)
{
	UnicodeString line;
	if (!prefix.isEmpty())
	{
		appendSpanColor(line, prefixColor);
		line.concat(GenOnlineStripSpans(prefix));
	}
	appendSpanColor(line, nameColor);
	line.concat(GenOnlineStripSpans(name));
	line.concat((WideChar)SENTENCE_SPAN_RESET);
	line.concat(GenOnlineStripSpans(rest));
	return line;
}

UnicodeString GenOnlineInGameChatLine(const UnicodeString &scope, Color scopeColor, const UnicodeString &name, Color nameColor, const UnicodeString &message)
{
	UnicodeString prefix;
	if (!scope.isEmpty())
	{
		prefix.format(L"[%ls] ", scope.str());
	}
	UnicodeString nameText;
	nameText.format(L"[%ls]", name.str());
	UnicodeString rest(L" ");
	rest.concat(message);
	return GenOnlineChatSpans(prefix, scopeColor, nameText, nameColor, rest);
}
