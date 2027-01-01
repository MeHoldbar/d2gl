#pragma once

#include "d2/structs.h"
#include "drops.h"
#include "graphic/object.h"
#include "graphic/texture.h"

namespace d2gl::modules {

// Connects the drop tracker to the game: reads items and areas, draws the page, takes its input.
class DropsPage : public drops::Canvas {
	drops::Tracker m_tracker;
	std::unique_ptr<Texture> m_texture;
	std::unique_ptr<Object> m_object;
	time_t m_config_time = 0;
	time_t m_last_second = 0;
	uint32_t m_frame = 0;
	bool m_in_game = false;

	DropsPage();
	~DropsPage() = default;

public:
	static DropsPage& Instance()
	{
		static DropsPage instance;
		return instance;
	}

	void frame();
	void leaveGame();
	bool onKey(int key, bool repeat);
	bool onMouse(UINT msg, int x, int y);
	bool onWheel(int delta, int x, int y);

	void rect(float x, float y, float w, float h, uint32_t color) override;
	void icon(const drops::Icon& icon, float x, float y, float w, float h, uint32_t color) override;
	void text(drops::Font font, const std::string& str, float x, float y, drops::Align align, uint32_t color) override;
	float textWidth(drops::Font font, const std::string& str) override;
	float pixel() override;

private:
	bool isShown();
	void loadConfig();
	void saveState();
	void scanGround(d2::UnitAny* player);
	void scanInventory(d2::UnitAny* player);
};

}
