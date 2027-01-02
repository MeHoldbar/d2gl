/*
	D2GL: Diablo 2 LoD Glide/DDraw to OpenGL Wrapper.

	Item boxes: optional background / border / text colors for ground item labels.
	A loot filter selects a style by writing the color code "\xFF" "c" followed by
	U+E000 + style number (0-127). Styles live in "pd2_box_styles.txt" next to Game.exe.

	This program is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 3 of the License, or
	(at your option) any later version.
*/

#pragma once

#include <cstdint>

namespace d2gl::item_box {

constexpr wchar_t STYLE_FIRST = 0xE000; // ÿc + U+E000..U+E07F : box style
constexpr wchar_t STYLE_LAST = 0xE07F;
constexpr wchar_t SOCKET_FIRST = 0xE101; // U+E101..U+E106 : 1-6 sockets
constexpr wchar_t SOCKET_LAST = 0xE106;
constexpr wchar_t POTION_FIRST = 0xE110; // U+E110 + color * 8 + level : potion bottle, level 1-5
constexpr wchar_t POTION_LAST = 0xE13F;
constexpr wchar_t INFUSION_FIRST = 0xE140; // U+E140..U+E146 : craft infusion gems
constexpr wchar_t INFUSION_LAST = 0xE146;
constexpr wchar_t SKILL_CHIP = 0xE160; // the word after it is drawn as a badge in the text color
constexpr wchar_t RUNEWORD_CHIP = 0xE161; // same, in its own color
constexpr wchar_t PRICE_CHIP = 0xE162; // same, in its own color
constexpr wchar_t HIGH_LEVEL_CHAR = 0xE150; // double arrow in the text color

struct Style {
	uint32_t background = 0x000000FF; // RRGGBBAA
	uint32_t border = 0x00000000;
	uint32_t text = 0xFFFFFFFF;
	float thickness = 1.0f;
	float scale = 1.0f; // text, box and clickable area, 0.4 - 1.5
	bool valid = false;
};

// Room added around the text of every box, in game pixels. Also grows the clickable area.
struct ExtraSize {
	int width = 0;
	int height = 0;
};

inline bool isStyleCode(wchar_t c) { return c >= STYLE_FIRST && c <= STYLE_LAST; }
inline bool isSocketChar(wchar_t c) { return c >= SOCKET_FIRST && c <= SOCKET_LAST; }

inline bool isPotionChar(wchar_t c) { return c >= POTION_FIRST && c <= POTION_LAST; }

inline bool isInfusionChar(wchar_t c) { return c >= INFUSION_FIRST && c <= INFUSION_LAST; }
inline bool isHighLevelChar(wchar_t c) { return c == HIGH_LEVEL_CHAR; }

// Number of characters taken by a style code starting at str, or 0.
inline int styleCodeLength(const wchar_t* str)
{
	return str[0] == 0xFF && str[1] == L'c' && isStyleCode(str[2]) ? 3 : 0;
}

// Number of characters in a badge starting at str (marker included), or 0. It ends at a space or any code.
int chipLength(const wchar_t* str);

// Badge colors, changed with a "chips <runeword> <price>" line (RRGGBBAA).
bool parseChipLine(const char* line, uint32_t colors[2]);
uint32_t runewordColor();
uint32_t priceColor();

// Color of the text cut out of a badge: the box color, or near black when that is too close to the badge.
uint32_t cutColor(uint32_t background, uint32_t text);

// Last style code in the string, or -1.
int findStyle(const wchar_t* str);

// Sockets are shown as a filled badge in the text color with the number cut out in the background color.
int socketCount(wchar_t c);
float socketSize(float font_size);

// Potion bottle: liquid color (RRGGBB00), how full it is (0-1) and its size.
uint32_t potionColor(wchar_t c);
float potionLevel(wchar_t c);
float potionHeight(float font_size);
float potionWidth(float font_size);

// Infusion gem color (RRGGBB00); the vampiric one is a skull. Infusions and the arrow are square.
uint32_t infusionColor(wchar_t c);
bool isInfusionSkull(wchar_t c);
float infusionSize(float font_size);
float highLevelSize(float font_size);

// Names are drawn from the last line up, so socket rings and the price at the end of a two-line
// label would land on the special name. Returns the label with them moved next to the base name.
// The runeword badge goes before the price. The result is valid until the next call.
const wchar_t* arrangeLines(const wchar_t* str);

// Items that play a filter sound instead of the game's own drop sound ("mute <code> <code>..." lines).
// Codes prefixed with "u-" or "s-" only match unidentified unique or set items.
enum class DropKind { Any, Unique, Set };
int parseMuteLine(const char* line);
bool isDropSoundMuted(const char* code, DropKind kind);

// Parses one line: "<number> <background> <border> <text> <thickness> [scale in percent]". Returns -1 if it is not a style.
int parseStyleLine(const char* line, Style& style);

// Parses "size <width> <height>".
bool parseSizeLine(const char* line, ExtraSize& extra);
// Extra room for this label, zero when it has no box style.
ExtraSize getExtraSize(const wchar_t* str);
// Size of this label's text and box, 1 when it has no box style.
float getScale(const wchar_t* str);
// Height the game reserves for a label.
inline int labelHeight(int line_count, int extra_height, float scale) { return (int)((float)(line_count * 18 + 2 + extra_height) * scale + 0.5f); }

// Style by number, or nullptr when it is missing or the game is online.
const Style* getStyle(int id);
bool isOnlineGame();

uint32_t lighten(uint32_t color, float amount);
bool isDark(uint32_t color);

}
