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

struct Style {
	uint32_t background = 0x000000FF; // RRGGBBAA
	uint32_t border = 0x00000000;
	uint32_t text = 0xFFFFFFFF;
	float thickness = 1.0f;
	bool valid = false;
};

inline bool isStyleCode(wchar_t c) { return c >= STYLE_FIRST && c <= STYLE_LAST; }
inline bool isSocketChar(wchar_t c) { return c >= SOCKET_FIRST && c <= SOCKET_LAST; }

inline bool isPotionChar(wchar_t c) { return c >= POTION_FIRST && c <= POTION_LAST; }

// Number of characters taken by a style code starting at str, or 0.
inline int styleCodeLength(const wchar_t* str)
{
	return str[0] == 0xFF && str[1] == L'c' && isStyleCode(str[2]) ? 3 : 0;
}

// Last style code in the string, or -1.
int findStyle(const wchar_t* str);

// Layout of the socket rings, relative to the font size.
struct SocketLayout {
	int rows[2] = { 0, 0 };
	int columns = 0;
};
SocketLayout socketLayout(wchar_t c);
float socketDiameter(float font_size);
float socketGap(float font_size);
float socketWidth(wchar_t c, float font_size);

// Potion bottle: liquid color (RRGGBB00), how full it is (0-1) and its size.
uint32_t potionColor(wchar_t c);
float potionLevel(wchar_t c);
float potionHeight(float font_size);
float potionWidth(float font_size);

// Parses one line: "<number> <background> <border> <text> <thickness>". Returns -1 if it is not a style.
int parseStyleLine(const char* line, Style& style);

// Style by number, or nullptr when it is missing or the game is online.
const Style* getStyle(int id);
bool isOnlineGame();

uint32_t lighten(uint32_t color, float amount);
bool isDark(uint32_t color);

}
