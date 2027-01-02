/*
	D2GL: Diablo 2 LoD Glide/DDraw to OpenGL Wrapper.
	Copyright (C) 2023  Bayaraa

	This program is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 3 of the License, or
	(at your option) any later version.

	This program is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with this program.  If not, see <https://www.gnu.org/licenses/>.
*/

#include "pch.h"
#include "font.h"
#include "item_box.h"
#include "helpers.h"

namespace d2gl {

Font::Font(GlyphSet* glyph_set, const FontCreateInfo& font_ci)
	: m_glyph_set(glyph_set), m_name(font_ci.name), m_size(font_ci.size), m_weight(font_ci.weight), m_letter_spacing(font_ci.letter_spacing), m_line_height(font_ci.line_height),
	m_shadow_intensity(font_ci.shadow_intensity), m_offset(font_ci.offset), m_symbol_offset(font_ci.symbol_offset), m_color(font_ci.color), m_bordered(font_ci.bordered)
{
	setSize();
	m_object = std::make_unique<Object>();
}

glm::vec2 Font::getTextSize(const wchar_t* str, const int max_chars)
{
	m_text_size = { 0.0f, 0.0f };
	const float line_height = getLineHeight();
	const float letter_spacing = getLetterSpacing();

	float advance = 0.0f;
	int char_num = 0;
	int line_num = 0;

	while (str[char_num] != L'\0') {
		if (const int skip = item_box::styleCodeLength(str + char_num)) {
			char_num += skip;
			continue;
		}
		if (str[char_num] == L'ÿ' && str[char_num + 1] == L'c') {
			const auto color_code = str[char_num + 2];
			if (g_text_colors.find(color_code) != g_text_colors.end()) {
				char_num += 3;
				continue;
			}
		}
		if (const int length = item_box::chipLength(str + char_num)) {
			advance += chipWidth(str + char_num, length);
			char_num += length;
			if (str[char_num] != L'\n' && str[char_num] != L'\0')
				advance += letter_spacing;
			continue;
		}
		if (str[char_num] == L'\n') {
			m_line_width[line_num] = advance;
			m_text_size.x = glm::max(m_text_size.x, advance);
			if (str[char_num + 1] != L'\0') {
				m_text_size.y += line_height;
				advance = 0.0f;
				line_num++;
			}
		} else if (item_box::isSocketChar(str[char_num])) {
			advance += item_box::socketSize(m_font_size);
			if (str[char_num + 1] != L'\n' && str[char_num + 1] != L'\0')
				advance += letter_spacing;
		} else if (item_box::isPotionChar(str[char_num])) {
			advance += item_box::potionWidth(m_font_size);
			if (str[char_num + 1] != L'\n' && str[char_num + 1] != L'\0')
				advance += letter_spacing;
		} else if (item_box::isInfusionChar(str[char_num])) {
			advance += item_box::infusionSize(m_font_size);
			if (str[char_num + 1] != L'\n' && str[char_num + 1] != L'\0')
				advance += letter_spacing;
		} else if (item_box::isHighLevelChar(str[char_num])) {
			advance += item_box::highLevelSize(m_font_size);
			if (str[char_num + 1] != L'\n' && str[char_num + 1] != L'\0')
				advance += letter_spacing;
		} else if (auto glyph = m_glyph_set->getGlyph(str[char_num])) {
			advance += glyph->advance * m_scale;
			if (str[char_num + 1] != L'\n' && str[char_num + 1] != L'\0')
				advance += letter_spacing;
		}
		if (max_chars > 0 && max_chars < char_num)
			break;
		char_num++;
	}

	m_line_count = line_num + 1;
	m_line_width[line_num] = advance;
	m_text_size.x = glm::max(m_text_size.x, advance);
	m_text_size.y += line_height - (line_height - m_font_size);

	return m_text_size;
}

void Font::drawText(const wchar_t* str, glm::vec2 pos, uint32_t color, bool framed)
{
	const auto line_height = getLineHeight();
	const auto letter_spacing = getLetterSpacing();
	auto text_offset = getTextOffset();

	glm::vec2 offset = text_offset;
	if (framed) {
		offset.x = text_offset.x = 0.0f;
		offset.y += (float)m_line_count * line_height - line_height;
	} else
		offset.y += (m_font_size - m_size) / 2.0f;

	if (m_align == TextAlign::Right)
		offset.x += m_text_size.x - m_line_width[0];
	else if (m_align == TextAlign::Center)
		offset.x += (m_text_size.x - m_line_width[0]) / 2.0f;

	uint32_t char_color = color;
	if (m_bordered) {
		uint32_t border_color = 0x443B29FF;
		if (color == 0xC22121FF)
			border_color = 0x4A1515FF;
		else if (color == 0xDFB67966)
			border_color = 0x443B2966;
		m_object->setColor(border_color, 2);
	} else {
		uint32_t color2 = 0xFFFFFFFF;
		uint8_t* opacity = (uint8_t*)&color2;
		*opacity = (uint8_t)(255.0f * m_opacity);
		m_object->setColor(color2, 2);
	}

	int char_num = 0;
	int line_num = 0;
	int trans_mask = 0x00000000;
	while (str[char_num] != L'\0') {
		if (const int skip = item_box::styleCodeLength(str + char_num)) {
			char_num += skip;
			continue;
		}
		if (str[char_num] == L'ÿ' && str[char_num + 1] == L'c') {
			const auto color_code = str[char_num + 2];
			if (g_text_colors.find(color_code) != g_text_colors.end()) {
				if (m_single_color) {
					char_num += 3;
					continue;
				}
				if (color_code == L'\x40' || color_code == L'\x41' || color_code == L'\x42' || color_code == L'\x43') {
					trans_mask = g_text_colors.at(color_code);
					char_color &= 0xFFFFFF00;
					char_color |= trans_mask;
				} else {
					char_color = g_text_colors.at(color_code);
					if (trans_mask) {
						char_color &= 0xFFFFFF00;
						char_color |= trans_mask;
					}
				}
				char_num += 3;
				continue;
			}
		}
		if (const int length = item_box::chipLength(str + char_num)) {
			offset.x += drawChip(str + char_num, length, pos + offset, char_color) + letter_spacing;
			char_num += length;
			continue;
		}
		if (str[char_num] == L'\n') {
			offset.x = text_offset.x;
			offset.y -= line_height;

			if (str[char_num + 1] == L'\0')
				break;
			line_num++;

			if (m_align == TextAlign::Right)
				offset.x += m_text_size.x - m_line_width[line_num];
			else if (m_align == TextAlign::Center)
				offset.x += (m_text_size.x - m_line_width[line_num]) / 2.0f;
		} else
			offset.x += drawChar(str[char_num], pos + offset, char_color) + letter_spacing;
		char_num++;
	}
	m_line_count = 0;
}

// Skill and runeword badges: small text on a filled box as tall as the socket badge.
constexpr float CHIP_TEXT = 0.76f; // text size, relative to the label
constexpr float CHIP_MARGIN = 0.34f; // before the badge
constexpr float CHIP_PADDING = 0.32f;
constexpr float CHIP_DIGIT_GAP = 0.16f; // between the level and the skill

inline wchar_t chipChar(wchar_t c) { return c >= L'a' && c <= L'z' ? (wchar_t)(c - 32) : c; }
inline bool isChipGap(const wchar_t* str, int i) { return i == 1 && str[1] >= L'0' && str[1] <= L'9' && str[2] > L'9'; }

float Font::chipWidth(const wchar_t* str, int length)
{
	float width = (CHIP_MARGIN + CHIP_PADDING * 2.0f) * m_font_size;
	for (int i = 1; i < length; i++) {
		if (const auto glyph = m_glyph_set->getGlyph(chipChar(str[i])))
			width += glyph->advance * m_scale * CHIP_TEXT;
		if (i + 1 < length)
			width += getLetterSpacing() * CHIP_TEXT;
		if (isChipGap(str, i))
			width += CHIP_DIGIT_GAP * m_font_size;
	}
	return width;
}

float Font::drawChip(const wchar_t* str, int length, glm::vec2 pos, uint32_t color)
{
	const float advance = chipWidth(str, length);
	const bool own_color = str[0] != item_box::SKILL_CHIP;
	const uint32_t chip_color = str[0] == item_box::PRICE_CHIP ? item_box::priceColor() : item_box::runewordColor();
	const uint32_t fill = own_color ? ((chip_color & 0xFFFFFF00) | (color & 0xFF)) : color;
	const uint32_t cut = own_color ? (item_box::isDark(chip_color) ? 0xFFFFFF00 : 0x1A140000) : (m_badge_color ? m_badge_color : (item_box::isDark(color) ? 0xFFFFFF00 : 0x00000000));

	// Whole screen pixels keep the edges sharp; one pixel less at the corners rounds them.
	const glm::vec2 scale = { App.viewport.size.x ? (float)App.viewport.size.x / (float)App.game.size.x : 1.0f, App.viewport.size.y ? (float)App.viewport.size.y / (float)App.game.size.y : 1.0f };
	const float height = item_box::socketSize(m_font_size);
	const glm::vec2 from = glm::round(glm::vec2(pos.x + CHIP_MARGIN * m_font_size, pos.y - m_font_size * 0.28f - height / 2.0f) * scale) / scale;
	const glm::vec2 size = glm::round(glm::vec2(advance - CHIP_MARGIN * m_font_size, height) * scale) / scale;
	const glm::vec2 pixel = 1.0f / scale;

	const auto rect = [&](glm::vec2 rect_pos, glm::vec2 rect_size) {
		m_object->setTexIds({ 0, 0 });
		m_object->setPosition(rect_pos);
		m_object->setSize(rect_size);
		m_object->setColor(fill, 1);
		m_object->setFlags(2);
		App.context->pushObject(m_object);
	};
	rect({ from.x + pixel.x, from.y }, { size.x - pixel.x * 2.0f, size.y });
	rect({ from.x, from.y + pixel.y }, { pixel.x, size.y - pixel.y * 2.0f });
	rect({ from.x + size.x - pixel.x, from.y + pixel.y }, { pixel.x, size.y - pixel.y * 2.0f });

	const float font_size = m_font_size, glyph_scale = m_scale, smoothness = m_smoothness, spacing = getLetterSpacing();
	const uint8_t shadow = m_shadow_level;
	m_font_size *= CHIP_TEXT, m_scale *= CHIP_TEXT, m_smoothness *= CHIP_TEXT, m_shadow_level = 0;
	glm::vec2 text = { pos.x + (CHIP_MARGIN + CHIP_PADDING) * font_size, pos.y - font_size * 0.28f * (1.0f - CHIP_TEXT) };
	for (int i = 1; i < length; i++) {
		text.x += drawChar(chipChar(str[i]), text, (cut & 0xFFFFFF00) | (color & 0xFF)) + spacing * CHIP_TEXT;
		if (isChipGap(str, i))
			text.x += CHIP_DIGIT_GAP * font_size;
	}
	m_font_size = font_size, m_scale = glyph_scale, m_smoothness = smoothness, m_shadow_level = shadow;
	return advance;
}

float Font::drawSockets(wchar_t c, glm::vec2 pos, uint32_t color)
{
	const float size = item_box::socketSize(m_font_size);
	// Without a box behind the text, pick whichever of black and white is readable on the badge.
	const uint32_t background = m_badge_color ? m_badge_color : (item_box::isDark(color) ? 0xFFFFFF00 : 0x00000000);
	drawIcon(size, pos, color, 8, 0.0f);
	return drawIcon(size, pos, (background & 0xFFFFFF00) | (color & 0xFF), 12, (float)item_box::socketCount(c));
}

float Font::drawPotion(wchar_t c, glm::vec2 pos, uint32_t color)
{
	const glm::vec2 size = { item_box::potionWidth(m_font_size), item_box::potionHeight(m_font_size) };
	m_object->setTexIds({ 0, 0 });
	// setTexCoord takes the bottom edge first; the shader draws from the top.
	m_object->setTexCoord({ 0.0f, 1.0f, 1.0f, 0.0f });
	m_object->setPosition({ pos.x, pos.y - m_font_size * 0.29f - size.y / 2.0f });
	m_object->setSize(size);
	m_object->setColor(item_box::potionColor(c) | (color & 0xFF));
	m_object->setExtra({ item_box::potionLevel(c), 1.0f });
	m_object->setFlags(9);
	App.context->pushObject(m_object);
	return size.x;
}

float Font::drawInfusion(wchar_t c, glm::vec2 pos, uint32_t color)
{
	return drawIcon(item_box::infusionSize(m_font_size), pos, item_box::infusionColor(c) | (color & 0xFF), 10, item_box::isInfusionSkull(c) ? 1.0f : 0.0f);
}

float Font::drawIcon(float size, glm::vec2 pos, uint32_t color, uint8_t flag, float extra)
{
	m_object->setTexIds({ 0, 0 });
	m_object->setTexCoord({ 0.0f, 1.0f, 1.0f, 0.0f });
	m_object->setPosition({ pos.x, pos.y - m_font_size * 0.28f - size / 2.0f });
	m_object->setSize({ size, size });
	m_object->setColor(color);
	m_object->setExtra({ extra, 1.0f });
	m_object->setFlags(flag);
	App.context->pushObject(m_object);
	return size;
}

float Font::drawChar(wchar_t c, glm::vec2 pos, uint32_t color)
{
	if (item_box::isSocketChar(c))
		return drawSockets(c, pos, color);
	if (item_box::isPotionChar(c))
		return drawPotion(c, pos, color);
	if (item_box::isInfusionChar(c))
		return drawInfusion(c, pos, color);
	if (item_box::isHighLevelChar(c))
		return drawIcon(item_box::highLevelSize(m_font_size), pos, color, 11, 0.0f);

	if (auto glyph = m_glyph_set->getGlyph(c)) {
		if (c == L' ')
			return glyph->advance * m_scale;

		glm::vec2 object_pos = pos + glyph->offset * m_scale;
		float weight = m_weight;
		if (m_glyph_set->isSymbol()) {
			object_pos.y += m_font_size * m_symbol_offset;
			weight = 1.0f + ((m_weight - 1.0f) * 0.5f);
		}

		m_object->setSize(glyph->size * m_scale);
		m_object->setTexIds({ glyph->tex_id, 0 });
		m_object->setTexCoord(glyph->tex_coord);
		m_object->setPosition(object_pos);
		m_object->setColor(color);

		if (m_shadow_level > 0) {
			m_object->setExtra({ m_shadow_intensity, 0.0f });
			m_object->setFlags(3, m_shadow_level, m_masking);
			App.context->pushObject(m_object);
		}
		m_object->setExtra({ m_smoothness, weight });
		m_object->setFlags(3, 0, m_masking, m_bordered);
		App.context->pushObject(m_object);

		return glyph->advance * m_scale;
	}

	return 0.0f;
}

#ifdef _HDTEXT
void Font::updateMetrics()
{
	m_size = App.hdt.size.value;
	m_weight = App.hdt.weight.value;
	m_letter_spacing = App.hdt.letter_spacing.value;
	m_line_height = App.hdt.line_height.value;
	m_shadow_intensity = App.hdt.shadow_intensity.value;
	m_offset.x = App.hdt.offset_x.value;
	m_offset.y = App.hdt.offset_y.value;
	m_symbol_offset = App.hdt.symbol_offset.value;
	setSize();
}

void Font::getMetrics()
{
	App.hdt.size.value = m_size;
	App.hdt.weight.value = m_weight;
	App.hdt.letter_spacing.value = m_letter_spacing;
	App.hdt.line_height.value = m_line_height;
	App.hdt.shadow_intensity.value = m_shadow_intensity;
	App.hdt.offset_x.value = m_offset.x;
	App.hdt.offset_y.value = m_offset.y;
	App.hdt.symbol_offset.value = m_symbol_offset;
}

char* Font::getMetricsString(uint8_t id)
{
	static char str[120] = "";
	sprintf_s(str, "%d | %s | %2.3f | %.3f | %.3f | %.3f | %.3f | %2.3f | %2.3f | %2.3f", id, m_name.c_str(), m_size, m_weight, m_letter_spacing, m_line_height, m_shadow_intensity, m_offset.x, m_offset.y, m_symbol_offset);
	return str;
}
#endif
}