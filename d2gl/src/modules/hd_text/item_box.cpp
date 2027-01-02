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
#include <cstring>
#include <set>
#include <sys/stat.h>

namespace d2gl::item_box {

namespace {
uint64_t muteKey(const char* code, size_t length, DropKind kind)
{
	// Codes in the game tables are padded with spaces.
	uint64_t key = (uint64_t)kind;
	for (size_t i = 0; i < 4; i++) {
		const char c = i < length && code[i] != '\0' ? code[i] : ' ';
		key = key << 8 | (uint8_t)c;
	}
	return key;
}

constexpr const char* STYLE_FILE = "pd2_box_styles.txt";
Style g_styles[128];
std::set<uint64_t> g_muted;
ExtraSize g_extra;
constexpr uint32_t CHIP_COLORS[2] = { 0x00F0BEFF, 0xFFC94AFF };
uint32_t g_chips[2] = { CHIP_COLORS[0], CHIP_COLORS[1] };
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
	g_muted.clear();
	g_extra = ExtraSize();
	g_chips[0] = CHIP_COLORS[0], g_chips[1] = CHIP_COLORS[1];

	char line[256];
	while (fgets(line, sizeof(line), file)) {
		Style style;
		const int id = parseStyleLine(line, style);
		if (id >= 0)
			g_styles[id] = style;
		else if (!parseSizeLine(line, g_extra) && !parseChipLine(line, g_chips))
			parseMuteLine(line);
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

int chipLength(const wchar_t* str)
{
	if (str[0] != SKILL_CHIP && str[0] != RUNEWORD_CHIP && str[0] != PRICE_CHIP)
		return 0;
	int length = 1;
	while (str[length] > L' ' && str[length] != 0xFF && !(str[length] >= 0xE000 && str[length] <= 0xF8FF))
		length++;
	return length;
}

bool parseChipLine(const char* line, uint32_t colors[2])
{
	unsigned int runeword = 0, price = 0;
#ifdef _MSC_VER
	if (sscanf_s(line, "chips %8x %8x", &runeword, &price) != 2)
#else
	if (sscanf(line, "chips %8x %8x", &runeword, &price) != 2)
#endif
		return false;
	colors[0] = runeword, colors[1] = price;
	return true;
}

uint32_t runewordColor() { return g_chips[0]; }
uint32_t priceColor() { return g_chips[1]; }

uint32_t cutColor(uint32_t background, uint32_t text)
{
	const auto light = [](uint32_t color) { return (float)((color >> 24) & 0xFF) * 0.299f + (float)((color >> 16) & 0xFF) * 0.587f + (float)((color >> 8) & 0xFF) * 0.114f; };
	const float difference = light(text) - light(background);
	return (difference > 0.0f ? difference : -difference) < 125.0f && light(text) > 125.0f ? 0x1A1414FF : background | 0xFF;
}

int socketCount(wchar_t c) { return isSocketChar(c) ? c - SOCKET_FIRST + 1 : 0; }
float socketSize(float font_size) { return font_size * 0.96f; }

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

float potionHeight(float font_size) { return font_size * 0.92f; }
float potionWidth(float font_size) { return potionHeight(font_size) * 0.8f; }

uint32_t infusionColor(wchar_t c)
{
	// blood, caster, safety, hitpower, vampiric, bountiful, brilliant
	static const uint32_t colors[7] = { 0xE5342C00, 0x8A4CF500, 0x35B53C00, 0x3D7DF000, 0xEFE9D800, 0xF2B52C00, 0xDCDCD800 };
	return colors[(c - INFUSION_FIRST) % 7];
}

bool isInfusionSkull(wchar_t c) { return c == INFUSION_FIRST + 4; }
float infusionSize(float font_size) { return font_size * 0.96f; }
float highLevelSize(float font_size) { return font_size * 0.96f; }

namespace {
// Runeword badge in front of the price one.
const wchar_t* arrangeChips(const wchar_t* str)
{
	static wchar_t buffer[1024];
	int price = -1, runeword = -1, length = 0;
	for (; str[length] != L'\0'; length++) {
		if (str[length] == PRICE_CHIP && price < 0)
			price = length;
		else if (str[length] == RUNEWORD_CHIP)
			runeword = length;
	}
	if (price < 0 || runeword < price || length >= 1024)
		return str;

	const int size = chipLength(str + runeword);
	wchar_t* out = buffer;
	const auto append = [&](int from, int to) {
		for (int i = from; i < to; i++)
			*out++ = str[i];
	};
	append(0, price);
	append(runeword, runeword + size);
	append(price, runeword);
	append(runeword + size, length);
	*out = L'\0';
	return buffer;
}
}

const wchar_t* arrangeLines(const wchar_t* str)
{
	static wchar_t buffer[1024];
	str = arrangeChips(str);

	int length = 0, newline = -1;
	bool styled = false;
	for (; str[length] != L'\0'; length++) {
		if (str[length] == L'\n') {
			if (newline >= 0)
				return str;
			newline = length;
		} else if (styleCodeLength(str + length))
			styled = true;
	}
	if (!styled || newline < 0 || str[newline + 1] == L'\0' || length >= 1024)
		return str;

	int start = newline + 1;
	while (str[start] != L'\0' && !isSocketChar(str[start]) && !chipLength(str + start) && !(str[start] == L'$' && str[start + 1] >= L'0' && str[start + 1] <= L'9'))
		start++;
	if (str[start] == L'\0')
		return str;
	while (start > newline + 1 && str[start - 1] == L' ')
		start--;

	wchar_t* out = buffer;
	const auto append = [&](int from, int to) {
		for (int i = from; i < to; i++)
			*out++ = str[i];
	};
	append(0, newline);
	append(start, length);
	append(newline, start);
	*out = L'\0';
	return buffer;
}

int parseMuteLine(const char* line)
{
	if (strncmp(line, "mute ", 5) != 0)
		return 0;

	int count = 0;
	const char* pos = line + 5;
	while (*pos) {
		const size_t length = strcspn(pos, " \t\r\n");
		if (length > 2 && pos[1] == '-' && (pos[0] == 'u' || pos[0] == 's')) {
			g_muted.insert(muteKey(pos + 2, length - 2, pos[0] == 'u' ? DropKind::Unique : DropKind::Set));
			count++;
		} else if (length > 0) {
			g_muted.insert(muteKey(pos, length, DropKind::Any));
			count++;
		}
		pos += length;
		pos += strspn(pos, " \t\r\n");
	}
	return count;
}

bool parseSizeLine(const char* line, ExtraSize& extra)
{
	int width = 0, height = 0;
#ifdef _MSC_VER
	if (sscanf_s(line, "size %d %d", &width, &height) != 2)
#else
	if (sscanf(line, "size %d %d", &width, &height) != 2)
#endif
		return false;
	const auto limit = [](int value) { return value < 0 ? 0 : (value > 20 ? 20 : value); };
	extra = { limit(width), limit(height) };
	return true;
}

ExtraSize getExtraSize(const wchar_t* str)
{
	return getStyle(findStyle(str)) ? g_extra : ExtraSize();
}

float getScale(const wchar_t* str)
{
	const auto style = getStyle(findStyle(str));
	return style ? style->scale : 1.0f;
}

bool isDropSoundMuted(const char* code, DropKind kind)
{
	if (isOnlineGame())
		return false;
	loadStyles();
	return g_muted.count(muteKey(code, 4, kind)) > 0;
}

int parseStyleLine(const char* line, Style& style)
{
	int id = -1;
	unsigned int background = 0, border = 0, text = 0;
	float thickness = 1.0f;
	int scale = 100;
#ifdef _MSC_VER
	const int count = sscanf_s(line, " %d %8x %8x %8x %f %d", &id, &background, &border, &text, &thickness, &scale);
#else
	const int count = sscanf(line, " %d %8x %8x %8x %f %d", &id, &background, &border, &text, &thickness, &scale);
#endif
	if (count < 4 || id < 0 || id > 127)
		return -1;

	style.background = background;
	style.border = border;
	style.text = text;
	style.thickness = thickness < 0.0f ? 0.0f : (thickness > 4.0f ? 4.0f : thickness);
	style.scale = (float)(scale < 40 ? 40 : (scale > 150 ? 150 : scale)) / 100.0f;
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
