/*
	D2GL: Diablo 2 LoD Glide/DDraw to OpenGL Wrapper.

	This program is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 3 of the License, or
	(at your option) any later version.
*/

#include "pch.h"
#include "helpers.h"
#include "item_box.h"

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <sys/stat.h>

namespace d2gl::item_box {

namespace {
constexpr const char* STYLE_FILE = "pd2_box_styles.txt";
Style g_styles[128];
time_t g_file_time = 0;
time_t g_last_check = 0;

void loadStyles()
{
	// Checked once a second, so edits show up without restarting the game.
	const time_t now = time(nullptr);
	if (now == g_last_check)
		return;
	g_last_check = now;

	struct stat info;
	if (stat(STYLE_FILE, &info) != 0 || info.st_mtime == g_file_time)
		return;

	FILE* file = nullptr;
#ifdef _MSC_VER
	if (fopen_s(&file, STYLE_FILE, "r") != 0)
		file = nullptr;
#else
	file = fopen(STYLE_FILE, "r");
#endif
	if (!file)
		return;

	g_file_time = info.st_mtime;
	for (auto& style : g_styles)
		style = Style();

	char line[256];
	while (fgets(line, sizeof(line), file)) {
		Style style;
		const int id = parseStyleLine(line, style);
		if (id >= 0)
			g_styles[id] = style;
	}
	fclose(file);
}
}

int findStyle(const wchar_t* str)
{
	int found = -1;
	for (int i = 0; str[i] != L'\0'; i++) {
		if (styleCodeLength(str + i))
			found = str[i + 2] - STYLE_FIRST;
	}
	return found;
}

SocketLayout socketLayout(wchar_t c)
{
	static const int rows[6][2] = { { 1, 0 }, { 1, 1 }, { 2, 1 }, { 2, 2 }, { 3, 2 }, { 3, 3 } };
	SocketLayout layout;
	if (isSocketChar(c)) {
		layout.rows[0] = rows[c - SOCKET_FIRST][0];
		layout.rows[1] = rows[c - SOCKET_FIRST][1];
		layout.columns = layout.rows[0];
	}
	return layout;
}

float socketDiameter(float font_size) { return font_size * 0.46f; }
float socketGap(float font_size) { return font_size * 0.08f; }

float socketWidth(wchar_t c, float font_size)
{
	const int columns = socketLayout(c).columns;
	return columns ? columns * socketDiameter(font_size) + (columns - 1) * socketGap(font_size) : 0.0f;
}

uint32_t potionColor(wchar_t c)
{
	// healing, mana, rejuvenation, stamina, antidote, thawing
	static const uint32_t colors[6] = { 0xE02A2400, 0x3F6BFF00, 0xA03CF000, 0xD9D4C400, 0x3FBF4A00, 0xE8B92E00 };
	return colors[((c - POTION_FIRST) >> 3) % 6];
}

float potionLevel(wchar_t c)
{
	static const float levels[8] = { 0.0f, 0.2f, 0.37f, 0.55f, 0.76f, 1.0f, 1.0f, 1.0f };
	return levels[(c - POTION_FIRST) & 7];
}

float potionHeight(float font_size) { return font_size * 1.05f; }
float potionWidth(float font_size) { return potionHeight(font_size) * 0.8f; }

int parseStyleLine(const char* line, Style& style)
{
	int id = -1;
	unsigned int background = 0, border = 0, text = 0;
	float thickness = 1.0f;
#ifdef _MSC_VER
	const int count = sscanf_s(line, " %d %8x %8x %8x %f", &id, &background, &border, &text, &thickness);
#else
	const int count = sscanf(line, " %d %8x %8x %8x %f", &id, &background, &border, &text, &thickness);
#endif
	if (count < 4 || id < 0 || id > 127)
		return -1;

	style.background = background;
	style.border = border;
	style.text = text;
	style.thickness = thickness < 0.0f ? 0.0f : (thickness > 4.0f ? 4.0f : thickness);
	style.valid = true;
	return id;
}

uint32_t lighten(uint32_t color, float amount)
{
	uint32_t result = color & 0xFF;
	for (int shift = 8; shift <= 24; shift += 8) {
		const float channel = (float)((color >> shift) & 0xFF);
		result |= (uint32_t)(channel + (255.0f - channel) * amount) << shift;
	}
	return result;
}

bool isDark(uint32_t color)
{
	const float r = (float)((color >> 24) & 0xFF), g = (float)((color >> 16) & 0xFF), b = (float)((color >> 8) & 0xFF);
	return r * 0.299f + g * 0.587f + b * 0.114f < 90.0f;
}

#ifndef ITEM_BOX_TEST
bool isOnlineGame()
{
	// D2Launch keeps the Battle.net game name here (1.13c); it is empty in single player.
	if (isVerNot(V_113c))
		return true;
	const HMODULE module = GetModuleHandleA("D2Launch.dll");
	if (!module)
		return false;
	const auto data = (const char**)((uintptr_t)module + 0x25ABC);
	if (IsBadReadPtr(data, sizeof(*data)) || !*data || IsBadReadPtr(*data, 0x30))
		return false;
	return (*data)[0x1B] != '\0';
}
#else
bool isOnlineGame() { return false; }
#endif

const Style* getStyle(int id)
{
	if (id < 0 || id > 127 || isOnlineGame())
		return nullptr;
	loadStyles();
	return g_styles[id].valid ? &g_styles[id] : nullptr;
}

}
