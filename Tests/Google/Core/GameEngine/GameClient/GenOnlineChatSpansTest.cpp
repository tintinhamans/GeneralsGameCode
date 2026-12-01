#include <gtest/gtest.h>
#include <string>
#include <vector>

#include "GameClient/GenOnlineChatWrap.h"
#include "WW3D2/render2dsentence.h"

namespace
{

// The colours of the spans as the sentence builder reads them, with -1 for a reset, and the text between them.
void ReadSpans(const UnicodeString &line, std::vector<int> &colors, std::wstring &text)
{
	const WideChar *p = line.str();
	while (*p != 0)
	{
		const int length = Sentence_Span_Length(p);
		if (length == 0)
		{
			text += *p++;
			continue;
		}
		colors.push_back(length == 4 ? (((p[1] - SENTENCE_SPAN_CHANNEL) << 16) | ((p[2] - SENTENCE_SPAN_CHANNEL) << 8) | (p[3] - SENTENCE_SPAN_CHANNEL)) : -1);
		p += length;
	}
}

}

TEST(GenOnlineChatSpans, ColoursPrefixNameAndRest)
{
	const UnicodeString line = GenOnlineChatSpans(UnicodeString(L"[12:30] "), GameMakeColor(1, 2, 3, 255), UnicodeString(L"Name"), GameMakeColor(200, 100, 0, 255), UnicodeString(L": hello"));
	std::vector<int> colors;
	std::wstring text;
	ReadSpans(line, colors, text);
	EXPECT_EQ(text, L"[12:30] Name: hello");
	ASSERT_EQ(colors.size(), 3u);
	EXPECT_EQ(colors[0], 0x010203);
	EXPECT_EQ(colors[1], 0xC86400);
	EXPECT_EQ(colors[2], -1);
}

TEST(GenOnlineChatSpans, LeavesOutAnEmptyPrefix)
{
	const UnicodeString line = GenOnlineChatSpans(UnicodeString::TheEmptyString, 0, UnicodeString(L"Name"), GameMakeColor(255, 255, 255, 255), UnicodeString(L" waves"));
	std::vector<int> colors;
	std::wstring text;
	ReadSpans(line, colors, text);
	EXPECT_EQ(text, L"Name waves");
	EXPECT_EQ(colors.size(), 2u);
}

TEST(GenOnlineChatSpans, StripsMarkersFromUserText)
{
	std::wstring injected = L"a";
	injected += (wchar_t)SENTENCE_SPAN_COLOR;
	injected += (wchar_t)(SENTENCE_SPAN_CHANNEL + 255);
	injected += (wchar_t)(SENTENCE_SPAN_CHANNEL);
	injected += (wchar_t)(SENTENCE_SPAN_CHANNEL);
	injected += (wchar_t)SENTENCE_SPAN_RESET;
	injected += L"b";
	const UnicodeString line = GenOnlineChatSpans(UnicodeString::TheEmptyString, 0, UnicodeString(injected.c_str()), 0, UnicodeString(injected.c_str()));
	std::vector<int> colors;
	std::wstring text;
	ReadSpans(line, colors, text);
	EXPECT_EQ(colors.size(), 2u);
}

TEST(GenOnlineChatSpans, SkipsAColourMarkerWithoutChannels)
{
	const WideChar cut[] = { SENTENCE_SPAN_COLOR, SENTENCE_SPAN_CHANNEL, L'x', 0 };
	EXPECT_EQ(Sentence_Span_Length(cut), 1);
	const WideChar end[] = { SENTENCE_SPAN_COLOR, 0 };
	EXPECT_EQ(Sentence_Span_Length(end), 1);
	const WideChar plain[] = { L'x', 0 };
	EXPECT_EQ(Sentence_Span_Length(plain), 0);
}

TEST(GenOnlineInGameChatLine, TagsTheScopeBeforeTheName)
{
	const UnicodeString line = GenOnlineInGameChatLine(UnicodeString(L"All"), GameMakeColor(255, 194, 15, 255), UnicodeString(L"Name"), GameMakeColor(0, 0, 255, 255), UnicodeString(L"gg"));
	std::vector<int> colors;
	std::wstring text;
	ReadSpans(line, colors, text);
	EXPECT_EQ(text, L"[All] [Name] gg");
	ASSERT_EQ(colors.size(), 3u);
	EXPECT_EQ(colors[0], 0xFFC20F);
	EXPECT_EQ(colors[1], 0x0000FF);
	EXPECT_EQ(colors[2], -1);
}

TEST(GenOnlineInGameChatLine, LeavesOutAnEmptyScope)
{
	const UnicodeString line = GenOnlineInGameChatLine(UnicodeString::TheEmptyString, 0, UnicodeString(L"Name"), GameMakeColor(0, 0, 255, 255), UnicodeString(L"push left"));
	std::vector<int> colors;
	std::wstring text;
	ReadSpans(line, colors, text);
	EXPECT_EQ(text, L"[Name] push left");
	EXPECT_EQ(colors.size(), 2u);
}
