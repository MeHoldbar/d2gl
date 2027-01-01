#include "pch.h"
#include "drops_page.h"
#include "d2/common.h"
#include "hd_text.h"
#include "hd_text/item_box.h"
#include "helpers.h"

#include <sys/stat.h>

namespace d2gl::modules {

namespace {
constexpr const char* CONFIG_FILE = "pd2_drops.txt";
constexpr const char* ICON_FILE = "pd2_drops.png";
constexpr const char* SAVE_FILE = "pd2_drops_save.txt";
constexpr int ICON_PAGE = 1024;

constexpr uint32_t ITEM_IDENTIFIED = 0x10;
constexpr uint32_t ITEM_NEW = 0x2000; // set when an item first drops
constexpr uint32_t ITEM_ETHEREAL = 0x400000;
constexpr uint32_t STAT_QUANTITY = 70;
constexpr uint32_t STAT_SOCKETS = 194;
constexpr int MAX_UNITS = 20000; // never loop forever on a broken list

std::string readFile(const char* path)
{
	std::ifstream file(path, std::ios::binary);
	return std::string((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}

std::wstring widen(const std::string& str)
{
	std::wstring out;
	for (const char c : str)
		out += (wchar_t)(uint8_t)c;
	return out;
}

// Unique and set names as written in the game's own tables (1.13c layout).
std::string tableName(char kind, uint32_t index)
{
	if (!d2::data_tables || !*d2::data_tables)
		return "";
	const uint8_t* tables = *d2::data_tables;
	const uint32_t offset = kind == 'u' ? 0xC24 : 0xC18, size = kind == 'u' ? 0x14C : 0x1B8;
	const auto records = *(const uint8_t* const*)(tables + offset);
	const auto count = *(const uint32_t*)(tables + offset + 4);
	if (!records || index >= count)
		return "";
	const auto name = (const char*)(records + index * size + 2);
	return std::string(name, strnlen(name, 32));
}

bool readItem(d2::UnitAny* unit, drops::ItemInfo& item)
{
	const auto data = unit->v110.pItemData;
	const auto text = d2::getItemText(unit->v110.dwClassId);
	if (!data || !text)
		return false;

	item.id = unit->v110.dwUnitId;
	const char* code = text + 0x80;
	for (int i = 0; i < 4 && code[i] && code[i] != ' '; i++)
		item.code += code[i];
	item.identified = (data->dwFlags & ITEM_IDENTIFIED) != 0;
	item.ethereal = (data->dwFlags & ITEM_ETHEREAL) != 0;

	switch ((int)data->dwQuality) {
		case 2:
		case 3: item.kind = 'n'; break;
		case 5: item.kind = 's'; break;
		case 7: item.kind = 'u'; break;
	}
	if ((item.kind == 'u' || item.kind == 's') && item.identified)
		item.name = tableName(item.kind, data->dwFileIndex);
	return true;
}

drops::ItemInfo readGroundItem(d2::UnitAny* unit, bool& valid)
{
	drops::ItemInfo item;
	valid = readItem(unit, item);
	if (valid) {
		item.sockets = (int)d2::getUnitStat(unit, STAT_SOCKETS);
		item.quantity = (int)d2::getUnitStat(unit, STAT_QUANTITY);
	}
	return item;
}

uint32_t fontId(drops::Font font)
{
	return font == drops::Font::Title ? 14 : font == drops::Font::Name ? 15 : 20;
}
}

DropsPage::DropsPage()
{
	m_object = std::make_unique<Object>();

	auto image = helpers::loadImageFile(ICON_FILE);
	if (image.data) {
		if (image.width == ICON_PAGE && image.height >= ICON_PAGE) {
			const uint32_t pages = (uint32_t)image.height / ICON_PAGE;
			TextureCreateInfo texture_ci;
			texture_ci.size = { ICON_PAGE, ICON_PAGE };
			texture_ci.layer_count = glm::max(pages, 2u); // an array texture needs more than one
			texture_ci.slot = TEXTURE_SLOT_ITEMS;
			texture_ci.filter = { GL_LINEAR, GL_LINEAR };
			m_texture = Context::createTexture(texture_ci);
			for (uint32_t i = 0; i < pages; i++)
				m_texture->fill(image.data + (size_t)i * ICON_PAGE * ICON_PAGE * 4, ICON_PAGE, ICON_PAGE, 0, 0, i);
		}
		helpers::clearImage(image);
	}
	m_tracker.parseSave(readFile(SAVE_FILE));
	m_tracker.leaveGame();
}

void DropsPage::loadConfig()
{
	struct stat info;
	if (stat(CONFIG_FILE, &info) != 0 || info.st_mtime == m_config_time)
		return;
	const auto text = readFile(CONFIG_FILE);
	if (text.empty())
		return;
	m_config_time = info.st_mtime;
	m_tracker.parseConfig(text);
}

void DropsPage::saveState()
{
	if (!m_tracker.takeDirty())
		return;
	const std::string temp = std::string(SAVE_FILE) + ".tmp";
	bool written = false;
	{
		std::ofstream file(temp, std::ios::binary | std::ios::trunc);
		file << m_tracker.save();
		file.flush();
		written = file.good();
	}
	if (written)
		MoveFileExA(temp.c_str(), SAVE_FILE, MOVEFILE_REPLACE_EXISTING);
}

void DropsPage::leaveGame()
{
	if (!m_in_game)
		return;
	m_in_game = false;
	saveState();
	m_tracker.leaveGame();
}

void DropsPage::scanGround(d2::UnitAny* player)
{
	const auto act = (uint8_t*)player->v110.pAct;
	if (!act)
		return;
	const bool update = m_tracker.needsUpdate();
	int left = MAX_UNITS;
	for (auto room = *(d2::Room1**)(act + 0x10); room && left > 0; room = room->pRoomNext, left--) {
		for (auto unit = room->pUnitFirst; unit && left > 0; unit = unit->v110.pListNext, left--) {
			if (unit->dwType != d2::UnitType::Item || !unit->v110.pItemData)
				continue;
			const bool seen = m_tracker.isSeen(unit->v110.dwUnitId);
			if (seen && !update)
				continue;
			bool valid;
			const auto item = readGroundItem(unit, valid);
			if (!valid)
				continue;
			if (!seen)
				m_tracker.onGround(item, (unit->v110.pItemData->dwFlags & ITEM_NEW) != 0);
			else
				m_tracker.onUpdate(item);
		}
	}
}

// Unidentified finds get their real name once the player identifies them.
void DropsPage::scanInventory(d2::UnitAny* player)
{
	const auto inventory = *(uint8_t**)((uint8_t*)player + 0x60);
	if (!inventory)
		return;
	int left = MAX_UNITS;
	for (auto unit = *(d2::UnitAny**)(inventory + 0x0C); unit && left > 0; left--) {
		if (unit->dwType != d2::UnitType::Item || !unit->v110.pItemData)
			break;
		drops::ItemInfo item;
		if (readItem(unit, item))
			m_tracker.onUpdate(item);
		unit = unit->v110.pItemData->pNextInvItem;
	}
}

bool DropsPage::isShown()
{
	return m_tracker.isOpen() && App.game.screen == GameScreen::InGame && !d2::isEscMenuOpen() && !(*d2::screen_shift & SCREENPANEL_LEFT);
}

void DropsPage::frame()
{
	if (App.game.screen != GameScreen::InGame || isVerNot(V_113c))
		return;
	const auto player = d2::getPlayerUnit();
	if (!player || !player->v110.pPath)
		return;

	const time_t now = time(nullptr);
	if (now != m_last_second) {
		m_last_second = now;
		loadConfig();
		saveState();
	}
	if (item_box::isOnlineGame())
		return;

	m_in_game = true;
	m_frame++;
	if (m_frame % 3 == 0)
		scanGround(player);
	if (m_frame % 20 == 0 && m_tracker.needsUpdate())
		scanInventory(player);
	m_tracker.enterLevel(*d2::level_no);

	if (!isShown() || !HDText::Instance().isActive() || !HDText::Instance().getFont(20))
		return;
	m_tracker.draw(*this, App.game.size.y, *d2::mouse_x, *d2::mouse_y);
}

bool DropsPage::onKey(int key, bool repeat)
{
	if (!m_in_game || App.game.screen != GameScreen::InGame || (d2::chat_open && *d2::chat_open) || d2::isEscMenuOpen())
		return false;
	if (key == VK_ESCAPE && isShown()) {
		if (!repeat)
			m_tracker.close();
		return true;
	}
	if (key != m_tracker.key())
		return false;
	if (!repeat)
		m_tracker.toggle();
	return true;
}

bool DropsPage::onMouse(UINT msg, int x, int y)
{
	if (!m_in_game || !isShown() || !m_tracker.contains(x, y))
		return false;
	switch (msg) {
		case WM_LBUTTONDOWN:
		case WM_LBUTTONDBLCLK: m_tracker.click(x, y); return true;
		case WM_RBUTTONDOWN:
		case WM_RBUTTONDBLCLK: return true;
	}
	return false;
}

bool DropsPage::onWheel(int delta, int x, int y)
{
	if (!m_in_game || !isShown() || !m_tracker.contains(x, y))
		return false;
	m_tracker.scroll(delta > 0 ? -1 : 1);
	return true;
}

void DropsPage::rect(float x, float y, float w, float h, uint32_t color)
{
	m_object->setFlags(2);
	m_object->setPosition({ x, y });
	m_object->setSize({ w, h });
	m_object->setColor(color);
	App.context->pushObject(m_object);
}

void DropsPage::icon(const drops::Icon& icon, float x, float y, float w, float h, uint32_t color)
{
	if (!m_texture)
		return;
	const float page = (float)ICON_PAGE;
	m_object->setFlags(13);
	m_object->setPosition({ x, y });
	m_object->setSize({ w, h });
	m_object->setColor(color);
	m_object->setTexIds(glm::vec<2, int16_t>((int16_t)icon.layer, (int16_t)0));
	// bottom edge first
	m_object->setTexCoord({ (float)icon.x / page, (float)(icon.y + icon.h) / page, (float)(icon.x + icon.w) / page, (float)icon.y / page });
	App.context->pushObject(m_object);
}

void DropsPage::text(drops::Font font_type, const std::string& str, float x, float y, drops::Align align, uint32_t color)
{
	const auto font = HDText::Instance().getFont(fontId(font_type));
	const auto wide = widen(str);
	const auto size = font->getTextSize(wide.c_str());
	if (align == drops::Align::Center)
		x -= size.x / 2.0f;
	else if (align == drops::Align::Right)
		x -= size.x;

	font->setShadow(0);
	font->setMasking(false);
	font->setAlign(TextAlign::Left);
	font->setOpacity((float)(color & 0xFF) / 255.0f);
	font->drawText(wide.c_str(), { x, y + font->getFontSize() * 0.28f - font->getTextOffset().y }, color | 0xFF, true);
	font->setOpacity(1.0f);
}

float DropsPage::textWidth(drops::Font font, const std::string& str)
{
	return HDText::Instance().getFont(fontId(font))->getTextSize(widen(str).c_str()).x;
}

float DropsPage::pixel()
{
	return App.viewport.size.x ? (float)App.game.size.x / (float)App.viewport.size.x : 1.0f;
}

}
