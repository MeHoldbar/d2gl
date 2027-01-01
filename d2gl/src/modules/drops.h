#pragma once

// Drop tracker: counting rules, saved state and page layout.
// Kept free of game and OpenGL types so it can be tested on its own.

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace d2gl::drops {

struct Icon {
	int layer = 0, x = 0, y = 0, w = 0, h = 0;
};

// What the page needs to know about an item on the ground or in the inventory.
struct ItemInfo {
	uint32_t id = 0;
	char kind = 0; // 'u' unique, 's' set, 'n' normal or superior, 0 anything else
	bool identified = false;
	bool ethereal = false;
	int sockets = 0;
	int quantity = 1;
	std::string code; // without padding
	std::string name; // table name, only for identified unique and set items
};

struct Entry {
	char kind = 0; // 'u', 's', 'c' item code, 'b' base item
	std::string match;
	std::vector<std::string> codes;
	bool eth_only = false;
	bool solo = false; // the only unique or set item on its base
	Icon icon;
	uint32_t color = 0xFFFFFFFF;
	std::string name, sub;
};

struct Drop {
	std::string key;
	int count = 0;
	bool unidentified = false;
	Icon icon;
	uint32_t color = 0xFFFFFFFF;
	std::string name, sub;
	std::vector<uint32_t> units; // unidentified items seen in this game
};

enum class Font { Title, Name, Small };
enum class Align { Left, Center, Right };

class Canvas {
public:
	virtual ~Canvas() = default;
	virtual void rect(float x, float y, float w, float h, uint32_t color) = 0;
	virtual void icon(const Icon& icon, float x, float y, float w, float h, uint32_t color) = 0;
	// y is the middle of the capital letters
	virtual void text(Font font, const std::string& str, float x, float y, Align align, uint32_t color) = 0;
	virtual float textWidth(Font font, const std::string& str) = 0;
	// size of one screen pixel; lines are placed on whole pixels so none gets lost
	virtual float pixel() = 0;
};

class Tracker {
	std::vector<Entry> m_entries;
	std::set<std::string> m_wss, m_perfect, m_flawless, m_low;
	Icon m_top[3];
	int m_key = '9';

	int m_maps = 0, m_wss_count = 0, m_perfect_count = 0, m_flawless_count = 0, m_low_count = 0;
	std::vector<Drop> m_drops; // newest first

	std::set<uint32_t> m_seen;
	std::set<int> m_visited;
	bool m_dirty = false;

	bool m_open = false, m_confirm = false;
	int m_scroll = 0, m_rows = 0;
	float m_left = 0, m_top_y = 0, m_width = 0, m_height = 0;

public:
	// configuration written by the editor
	void parseConfig(const std::string& text);
	// saved counts
	void parseSave(const std::string& text);
	std::string save() const;
	bool takeDirty() { const bool d = m_dirty; m_dirty = false; return d; }

	int key() const { return m_key; }

	// game events
	void leaveGame();
	bool isSeen(uint32_t id) const { return m_seen.count(id) > 0; }
	void onGround(const ItemInfo& item, bool is_new);
	void onUpdate(const ItemInfo& item); // any unique or set item in view
	bool needsUpdate() const;
	void enterLevel(int level);
	static bool isMap(int level);

	// page
	bool isOpen() const { return m_open; }
	void toggle() { m_open = !m_open; m_confirm = false; }
	void close() { m_open = m_confirm = false; }
	void draw(Canvas& canvas, int screen_h, int mouse_x, int mouse_y);
	bool contains(int x, int y) const;
	void click(int x, int y);
	void scroll(int rows);
	void reset();

	int perfectGems() const { return m_perfect_count + m_flawless_count / 3; }
	int maps() const { return m_maps; }
	int wss() const { return m_wss_count; }
	int lowRunes() const { return m_low_count; }
	const std::vector<Drop>& list() const { return m_drops; }

private:
	void add(const std::string& key, int count, bool unidentified, uint32_t unit, const Icon& icon, uint32_t color, const std::string& name, const std::string& sub);
	void addEntry(const Entry& entry, const ItemInfo& item, int count);
	const Entry* findNamed(const ItemInfo& item) const;
	bool inButton(int which, int x, int y) const;
	void buttonRect(int which, float& x, float& y, float& w, float& h) const;
};

}
