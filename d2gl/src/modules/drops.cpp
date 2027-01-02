#include "pch.h"
#include "drops.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <sstream>

namespace d2gl::drops {

namespace {
const uint32_t GOLD = 0xC7B377FF, WHITE = 0xFFFFFFFF, SOFT = 0xEBE9E4FF, GREY = 0x9C9A94FF;

std::vector<std::string> split(const std::string& line, char by)
{
	std::vector<std::string> out;
	size_t start = 0;
	for (;;) {
		const size_t end = line.find(by, start);
		out.push_back(line.substr(start, end == std::string::npos ? end : end - start));
		if (end == std::string::npos)
			return out;
		start = end + 1;
	}
}

std::vector<std::string> words(const std::string& str)
{
	std::vector<std::string> out;
	std::istringstream stream(str);
	std::string word;
	while (stream >> word)
		out.push_back(word);
	return out;
}

Icon parseIcon(const std::string& str)
{
	const auto w = words(str);
	Icon icon;
	if (w.size() == 5)
		icon = { atoi(w[0].c_str()), atoi(w[1].c_str()), atoi(w[2].c_str()), atoi(w[3].c_str()), atoi(w[4].c_str()) };
	return icon;
}

std::string iconText(const Icon& i)
{
	return std::to_string(i.layer) + " " + std::to_string(i.x) + " " + std::to_string(i.y) + " " + std::to_string(i.w) + " " + std::to_string(i.h);
}

std::string hex(uint32_t v)
{
	const char* digits = "0123456789ABCDEF";
	std::string out(8, '0');
	for (int i = 7; i >= 0; i--, v >>= 4)
		out[i] = digits[v & 15];
	return out;
}

// The game table keeps 31 characters; a few names end in a space.
std::string tableForm(std::string name)
{
	name = name.substr(0, 31);
	while (!name.empty() && name.back() == ' ')
		name.pop_back();
	return name;
}

uint32_t parseColor(const std::string& str) { return (uint32_t)strtoul(str.c_str(), nullptr, 16); }

template <typename F>
void eachLine(const std::string& text, F f)
{
	std::istringstream stream(text);
	std::string line;
	while (std::getline(stream, line)) {
		if (!line.empty() && line.back() == '\r')
			line.pop_back();
		if (!line.empty() && line[0] != '#')
			f(line);
	}
}

uint32_t dim(uint32_t color, float amount)
{
	return (color & 0xFFFFFF00) | (uint32_t)((float)(color & 0xFF) * amount);
}
}

void Tracker::parseConfig(const std::string& text)
{
	m_entries.clear();
	m_wss.clear();
	m_perfect.clear();
	m_flawless.clear();
	m_low.clear();
	m_key = '9';
	int top = 0;

	eachLine(text, [&](const std::string& line) {
		if (line.rfind("item|", 0) == 0) {
			const auto f = split(line, '|');
			if (f.size() < 10 || f[1].empty())
				return;
			Entry e;
			e.kind = f[1][0];
			e.match = tableForm(f[2]);
			e.codes = words(f[3]);
			e.eth_only = f[4] == "1";
			e.solo = f[5] == "1";
			e.icon = parseIcon(f[6]);
			e.color = parseColor(f[7]);
			e.name = f[8];
			e.sub = f[9];
			m_entries.push_back(e);
			return;
		}
		auto w = words(line);
		if (w.size() < 2)
			return;
		const std::string head = w[0];
		w.erase(w.begin());
		if (head == "key")
			m_key = atoi(w[0].c_str());
		else if (head == "top" && top < 3)
			m_top[top++] = parseIcon(line.substr(4));
		else if (head == "wss")
			m_wss.insert(w.begin(), w.end());
		else if (head == "perfect")
			m_perfect.insert(w.begin(), w.end());
		else if (head == "flawless")
			m_flawless.insert(w.begin(), w.end());
		else if (head == "low")
			m_low.insert(w.begin(), w.end());
	});
}

void Tracker::parseSave(const std::string& text)
{
	m_maps = m_wss_count = m_perfect_count = m_flawless_count = m_low_count = 0;
	m_drops.clear();
	eachLine(text, [&](const std::string& line) {
		if (line.rfind("drop|", 0) == 0) {
			const auto f = split(line, '|');
			if (f.size() < 8)
				return;
			Drop d;
			d.key = f[1];
			d.count = atoi(f[2].c_str());
			d.unidentified = f[3] == "1";
			d.icon = parseIcon(f[4]);
			d.color = parseColor(f[5]);
			d.name = f[6];
			d.sub = f[7];
			if (d.count > 0)
				m_drops.push_back(d);
			return;
		}
		const auto w = words(line);
		if (w.size() < 2)
			return;
		const int value = (std::max)(0, atoi(w[1].c_str()));
		if (w[0] == "maps")
			m_maps = value;
		else if (w[0] == "wss")
			m_wss_count = value;
		else if (w[0] == "perfect")
			m_perfect_count = value;
		else if (w[0] == "flawless")
			m_flawless_count = value;
		else if (w[0] == "low")
			m_low_count = value;
	});
}

std::string Tracker::save() const
{
	std::string out = "# Drops page. Written by the game, cleared with its Reset button.\n";
	const auto line = [&](const char* name, int value) { out += std::string(name) + " " + std::to_string(value) + "\n"; };
	line("maps", m_maps);
	line("wss", m_wss_count);
	line("perfect", m_perfect_count);
	line("flawless", m_flawless_count);
	line("low", m_low_count);
	for (const auto& d : m_drops)
		out += "drop|" + d.key + "|" + std::to_string(d.count) + "|" + (d.unidentified ? "1" : "0") + "|" + iconText(d.icon) + "|" + hex(d.color) + "|" + d.name + "|" + d.sub + "\n";
	return out;
}

void Tracker::leaveGame()
{
	m_seen.clear();
	m_visited.clear();
	// Unit ids only mean something within one game.
	for (auto& d : m_drops)
		d.units.clear();
	close();
}

bool Tracker::isMap(int level)
{
	static const std::set<int> others = {
		153, // Cathedral of Light basement is reached from its map
		157, 159, 166, // arenas
		161, 162, 163, // Rathma
		168, // Uber Ancients
		173, // Butcher event
		185, // Uber Tristram
		188, 189, // Lucion
		202, 203, 204, 205, 206, // guild halls
		207, // tomb event
	};
	return level >= 138 && level <= 210 && !others.count(level);
}

void Tracker::enterLevel(int level)
{
	static const int START = -1;
	if (level <= 0) // loading
		return;
	if (m_visited.count(level)) {
		m_visited.erase(START);
		if (isMap(level))
			m_visited.insert(START);
		return;
	}
	// A second map level reached from inside a map is still the same run.
	const bool from_map = m_visited.count(START) > 0;
	m_visited.insert(level);
	if (isMap(level)) {
		if (!from_map) {
			m_maps++;
			m_dirty = true;
		}
		m_visited.insert(START);
	} else
		m_visited.erase(START);
}

void Tracker::add(const std::string& key, int count, bool unidentified, uint32_t unit, const Icon& icon, uint32_t color, const std::string& name, const std::string& sub)
{
	Drop drop;
	const auto it = std::find_if(m_drops.begin(), m_drops.end(), [&](const Drop& d) { return d.key == key; });
	if (it != m_drops.end()) {
		drop = *it;
		m_drops.erase(it);
	}
	drop.key = key;
	drop.count += count;
	drop.unidentified = unidentified;
	drop.icon = icon;
	drop.color = color;
	drop.name = name;
	drop.sub = sub;
	if (unidentified)
		drop.units.push_back(unit);
	m_drops.insert(m_drops.begin(), drop);
	m_scroll = 0;
	m_dirty = true;
}

void Tracker::addEntry(const Entry& e, const ItemInfo& item, int count)
{
	std::string key = std::string(1, e.kind) + ":" + e.match, name = e.name, sub = e.sub;
	if (e.kind == 'b') {
		if (item.ethereal) {
			key += ":eth";
			name = "Ethereal " + name;
		}
		if (item.sockets > 0) {
			key += ":" + std::to_string(item.sockets);
			sub = std::to_string(item.sockets) + (item.sockets == 1 ? " socket" : " sockets");
		}
	} else if (e.kind != 'c') {
		key += ":" + item.code;
		if (item.ethereal) {
			key += ":eth";
			sub = "Ethereal " + sub;
		}
	}
	add(key, count, false, 0, e.icon, e.color, name, sub);
}

const Entry* Tracker::findNamed(const ItemInfo& item) const
{
	for (const auto& e : m_entries)
		if (e.kind == item.kind && e.match == tableForm(item.name) && (!e.eth_only || item.ethereal) && std::find(e.codes.begin(), e.codes.end(), item.code) != e.codes.end())
			return &e;
	return nullptr;
}

void Tracker::onGround(const ItemInfo& item, bool is_new)
{
	if (!m_seen.insert(item.id).second || !is_new)
		return;

	const int count = (std::max)(1, item.quantity);
	const auto tally = [&](const std::set<std::string>& codes, int& counter) {
		if (codes.count(item.code)) {
			counter += count;
			m_dirty = true;
		}
	};
	tally(m_wss, m_wss_count);
	tally(m_perfect, m_perfect_count);
	tally(m_flawless, m_flawless_count);
	tally(m_low, m_low_count);

	if (item.kind == 'u' || item.kind == 's') {
		if (item.identified) {
			if (const auto e = findNamed(item)) {
				addEntry(*e, item, 1);
				return;
			}
		} else {
			for (const auto& e : m_entries) {
				if (e.kind != item.kind || (e.eth_only && !item.ethereal) || std::find(e.codes.begin(), e.codes.end(), item.code) == e.codes.end())
					continue;
				if (e.solo)
					addEntry(e, item, 1);
				else {
					const std::string base = item.ethereal ? "Ethereal " + e.sub : e.sub;
					add(std::string("?") + item.kind + ":" + item.code + (item.ethereal ? ":eth" : ""), 1, true, item.id, e.icon, e.color, (item.kind == 'u' ? "Unique " : "Set ") + base, "Not identified");
				}
				return;
			}
		}
		// not a chosen unique: a code rule may still want it
	}
	for (const auto& e : m_entries) {
		if (std::find(e.codes.begin(), e.codes.end(), item.code) == e.codes.end())
			continue;
		if (e.kind == 'c' || (e.kind == 'b' && item.kind == 'n' && (!e.eth_only || item.ethereal))) {
			addEntry(e, item, e.kind == 'c' ? count : 1);
			return;
		}
	}
}

bool Tracker::needsUpdate() const
{
	for (const auto& d : m_drops)
		if (d.unidentified)
			return true;
	return false;
}

void Tracker::onUpdate(const ItemInfo& item)
{
	if (item.kind != 'u' && item.kind != 's')
		return;
	const std::string key = std::string("?") + item.kind + ":" + item.code + (item.ethereal ? ":eth" : "");
	const auto it = std::find_if(m_drops.begin(), m_drops.end(), [&](const Drop& d) { return d.unidentified && d.key == key; });
	if (it == m_drops.end())
		return;
	const auto unit = std::find(it->units.begin(), it->units.end(), item.id);

	if (!item.identified) {
		// Waiting since an earlier game: remember it under its new id.
		if (unit == it->units.end() && (int)it->units.size() < it->count)
			it->units.push_back(item.id);
		return;
	}
	if (unit == it->units.end())
		return;

	it->units.erase(unit);
	if (--it->count <= 0)
		m_drops.erase(it);
	m_dirty = true;
	if (const auto e = findNamed(item))
		addEntry(*e, item, 1);
}

void Tracker::reset()
{
	m_maps = m_wss_count = m_perfect_count = m_flawless_count = m_low_count = 0;
	m_drops.clear();
	m_scroll = 0;
	m_dirty = true;
}

// ---- page

bool Tracker::contains(int x, int y) const
{
	return m_open && x >= m_left && x < m_left + m_width && y >= m_top_y && y < m_top_y + m_height;
}

// 0: reset, 1: cancel in the dialog, 2: reset in the dialog
void Tracker::buttonRect(int which, float& x, float& y, float& w, float& h) const
{
	w = 78.0f;
	h = 20.0f;
	const float middle = m_left + m_width / 2.0f;
	if (which == 0) {
		x = middle - w / 2.0f;
		y = m_top_y + m_height - h - 9.0f;
	} else {
		x = which == 1 ? middle - w - 6.0f : middle + 6.0f;
		y = m_top_y + m_height / 2.0f + 14.0f;
	}
}

bool Tracker::inButton(int which, int px, int py) const
{
	float x, y, w, h;
	buttonRect(which, x, y, w, h);
	return px >= x && px < x + w && py >= y && py < y + h;
}

void Tracker::click(int x, int y)
{
	if (m_confirm) {
		if (inButton(2, x, y))
			reset();
		if (inButton(1, x, y) || inButton(2, x, y))
			m_confirm = false;
	} else if (inButton(0, x, y))
		m_confirm = true;
}

void Tracker::scroll(int rows)
{
	if (!m_confirm)
		m_scroll = (std::max)(0, (std::min)(m_scroll + rows, (int)m_drops.size() - m_rows));
}

void Tracker::draw(Canvas& c, int screen_h, int mouse_x, int mouse_y)
{
	const float HEAD = 116.0f, ROW = 32.0f, FOOT = 36.0f;
	m_left = 10.0f;
	m_top_y = 8.0f;
	m_width = 300.0f;
	// Down to the top of the life globe, rounded to whole rows.
	m_rows = (std::max)(3, (int)(((float)screen_h - 108.0f - m_top_y - HEAD - FOOT) / ROW));
	m_height = HEAD + (float)m_rows * ROW + FOOT;
	scroll(0);

	const float left = m_left, top = m_top_y, right = left + m_width, middle = left + m_width / 2.0f;
	const float px = c.pixel();
	const auto snap = [&](float v) { return std::floor(v / px + 0.5f) * px; };
	const auto frame = [&](float x, float y, float w, float h, float line, uint32_t color) {
		w = snap(x + w);
		h = snap(y + h);
		x = snap(x);
		y = snap(y);
		w -= x;
		h -= y;
		line = (std::max)(px, snap(line));
		c.rect(x, y, w, line, color);
		c.rect(x, y + h - line, w, line, color);
		c.rect(x, y + line, line, h - line * 2.0f, color);
		c.rect(x + w - line, y + line, line, h - line * 2.0f, color);
	};
	const auto button = [&](int which, const std::string& label, uint32_t back, uint32_t border, uint32_t color, bool active) {
		float x, y, w, h;
		buttonRect(which, x, y, w, h);
		const bool hover = active && inButton(which, mouse_x, mouse_y);
		// the same pixels as the frame around it
		const float x0 = snap(x), y0 = snap(y), w0 = snap(x + w) - x0, h0 = snap(y + h) - y0;
		c.rect(x0, y0, w0, h0, back);
		if (hover)
			c.rect(x0, y0, w0, h0, 0xFFFFFF22);
		frame(x, y, w, h, 0.5f, border);
		c.text(Font::Name, label, x + w / 2.0f, y + h / 2.0f, Align::Center, color);
	};

	c.rect(left, top, m_width, m_height, 0x000000DD);
	frame(left, top, m_width, m_height, 1.5f, 0x5D4D31FF);
	frame(left + 2.0f, top + 2.0f, m_width - 4.0f, m_height - 4.0f, 0.5f, 0x8D774CFF);

	c.text(Font::Title, "Drops", middle, top + 16.0f, Align::Center, GOLD);
	c.text(Font::Small, std::to_string(m_maps) + (m_maps == 1 ? " map run" : " maps run"), middle, top + 32.0f, Align::Center, SOFT);

	const char* labels[3] = { "WSS", "Perfect Gem", "Low Rune" };
	const int values[3] = { m_wss_count, perfectGems(), m_low_count };
	for (int i = 0; i < 3; i++) {
		const float x = middle + (float)(i - 1) * 92.0f;
		const auto& icon = m_top[i];
		if (icon.h) {
			const float scale = 24.0f / (float)icon.h;
			c.icon(icon, x - (float)icon.w * scale / 2.0f, top + 43.0f, (float)icon.w * scale, 24.0f, WHITE);
		}
		c.text(Font::Title, std::to_string(values[i]), x, top + 79.0f, Align::Center, WHITE);
		c.text(Font::Small, labels[i], x, top + 94.0f, Align::Center, GOLD);
	}
	c.rect(left + 12.0f, snap(top + 107.0f), m_width - 24.0f, (std::max)(px, snap(1.0f)), 0x8D774CFF);

	if (m_drops.empty())
		c.text(Font::Name, "No drops yet", middle, top + HEAD + 30.0f, Align::Center, GREY);

	for (int i = 0; i < m_rows && m_scroll + i < (int)m_drops.size(); i++) {
		const auto& d = m_drops[m_scroll + i];
		const float y = top + HEAD - 4.0f + (float)i * ROW;
		const float fade = d.unidentified ? 0.6f : 1.0f;
		if (i)
			c.rect(left + 12.0f, snap(y), m_width - 24.0f, px, 0x2C2618FF);
		if (d.icon.w && d.icon.h) {
			const float scale = (std::min)(1.0f, (std::min)(30.0f / (float)d.icon.w, 28.0f / (float)d.icon.h));
			const float w = (float)d.icon.w * scale, h = (float)d.icon.h * scale;
			c.icon(d.icon, left + 29.0f - w / 2.0f, y + 16.25f - h / 2.0f, w, h, dim(WHITE, fade));
		}
		float room = m_width - 52.0f - 14.0f;
		if (d.count > 1) {
			const std::string count = "x" + std::to_string(d.count);
			c.text(Font::Name, count, right - 14.0f, y + 16.0f, Align::Right, WHITE);
			room -= c.textWidth(Font::Name, count) + 8.0f;
		}
		const Font font = c.textWidth(Font::Name, d.name) > room ? Font::Small : Font::Name;
		c.text(font, d.name, left + 52.0f, y + (d.sub.empty() ? 16.0f : 11.5f), Align::Left, dim(d.color, fade));
		if (!d.sub.empty())
			c.text(Font::Small, d.sub, left + 52.0f, y + 23.0f, Align::Left, dim(GREY, fade));
	}
	if ((int)m_drops.size() > m_rows) {
		const float track = (float)m_rows * ROW - 8.0f, size = track * (float)m_rows / (float)m_drops.size();
		const float y = top + HEAD + (track - size) * (float)m_scroll / (float)((int)m_drops.size() - m_rows);
		c.rect(right - 7.0f, top + HEAD, 2.0f, track, 0x2C2618FF);
		c.rect(right - 7.0f, y, 2.0f, size, 0x8D774CFF);
	}

	button(0, "Reset", 0x1D1710FF, 0x8D774CFF, GOLD, !m_confirm);

	if (m_confirm) {
		c.rect(left + 2.5f, top + 2.5f, m_width - 5.0f, m_height - 5.0f, 0x000000AA);
		const float y = top + m_height / 2.0f - 46.0f;
		c.rect(left + 24.0f, y, m_width - 48.0f, 92.0f, 0x0B0906FF);
		frame(left + 24.0f, y, m_width - 48.0f, 92.0f, 1.0f, 0x8D774CFF);
		c.text(Font::Title, "Reset everything?", middle, y + 20.0f, Align::Center, GOLD);
		c.text(Font::Small, "All counts and drops will be deleted.", middle, y + 40.0f, Align::Center, SOFT);
		button(1, "Cancel", 0x1D1710FF, 0x8D774CFF, GOLD, true);
		button(2, "Reset", 0x5A1713FF, 0xA5392FFF, SOFT, true);
	}
}

}
