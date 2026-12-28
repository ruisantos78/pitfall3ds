#pragma once
#include <3ds.h>
#include <citro2d.h>
#include "types.hpp"

struct World;
struct Player;

enum MenuAction : uint8_t {
    MACT_NONE = 0,
    MACT_START_GAME,
    MACT_OPEN_OPTIONS,
    MACT_CLOSE_OPTIONS,
    MACT_RESUME,
    MACT_RESTART,
    MACT_MAIN_MENU,
    MACT_TOGGLE_LANG,
    MACT_TOGGLE_SOUND,
    MACT_TOGGLE_MINIMAP,
    MACT_EXIT_APP
};

class HUD2D {
public:
    bool init();
    void shutdown();

    void renderBottomScreen(GameState state, const World& world, const Player& player,
                            const Settings& settings, float slider3D, int menuIndex,
                            bool fromPause);

    MenuAction handleMenuInput(GameState state, const InputState& in, int& menuIndex,
                               bool fromPause, bool& touchTriggered);

    static int getMenuItemCount(GameState state);

private:
    void drawRect(float x, float y, float w, float h, u32 color);
    void drawBorderedBox(float x, float y, float w, float h, u32 fill, u32 border, float thick = 1.0f);
    void drawText(const char* str, float x, float y, float scale, u32 color, u32 flags = C2D_AlignLeft);
    void drawMinimap(float x, float y, float w, float h,
                     const World& world, const Player& player, int screenIndex);
    void drawTunnelRadar(float x, float y, float w, float h,
                         const World& world, const Player& player, int screenIndex, Lang lang);
    void drawButton(float x, float y, float w, float h, const char* label,
                    bool selected, u32 accentColor);

    void renderMenu(const Settings& settings, int menuIndex);
    void renderOptions(const Settings& settings, int menuIndex);
    void renderPlayingHUD(const World& world, const Player& player,
                          const Settings& settings, float slider3D);
    void renderPaused(const Settings& settings, int menuIndex);
    void renderGameOver(const Player& player, const Settings& settings, int menuIndex);

    C3D_RenderTarget* m_targetBottom = nullptr;
    C2D_TextBuf m_textBuf = nullptr;
};
