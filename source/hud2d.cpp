#include "hud2d.hpp"
#include "world.hpp"
#include "player.hpp"
#include "map_data.hpp"
#include <cstdio>
#include <cmath>

namespace {

static const char* deathReasonText(DeathReason r, Lang lang) {
    if (lang == LANG_EN) {
        switch (r) {
            case DEATH_TIME_UP:    return "Time's up!";
            case DEATH_CROC_BITE:  return "Bitten by a crocodile!";
            case DEATH_CROC_MOUTH: return "Stepped into open croc jaws!";
            case DEATH_QUICKSAND:  return "Quicksand opened beneath you!";
            case DEATH_ABYSS:      return "Sank into the abyss / pit!";
            case DEATH_FIRE:       return "Burned by the campfire!";
            case DEATH_SPIKES:     return "Impaled on pit spikes!";
            case DEATH_CAVE:       return "Crushed on cave ceiling!";
            case DEATH_SCORPION:   return "Stung by a scorpion!";
            case DEATH_SNAKE:      return "Bitten by a rattlesnake!";
            default:               return "You lost all lives!";
        }
    } else {
        switch (r) {
            case DEATH_TIME_UP:    return "Tempo esgotado!";
            case DEATH_CROC_BITE:  return "Mordido pelo jacare!";
            case DEATH_CROC_MOUTH: return "Caiu na boca do jacare!";
            case DEATH_QUICKSAND:  return "Areia movedica abriu sob voce!";
            case DEATH_ABYSS:      return "Afundou no abismo / poco!";
            case DEATH_FIRE:       return "Queimado pela fogueira!";
            case DEATH_SPIKES:     return "Espetado nos espinhos!";
            case DEATH_CAVE:       return "Esmagado no teto da caverna!";
            case DEATH_SCORPION:   return "Picado pelo escorpiao!";
            case DEATH_SNAKE:      return "Mordido por cascavel!";
            default:               return "Perdeu todas as vidas!";
        }
    }
}

struct BtnRect { float x, y, w, h; MenuAction act; };

static int getButtons(GameState state, BtnRect* out) {
    if (state == STATE_MENU) {
        out[0] = {40, 120, 240, 28, MACT_START_GAME};
        out[1] = {40, 154, 240, 28, MACT_OPEN_OPTIONS};
        out[2] = {40, 188, 240, 28, MACT_EXIT_APP};
        return 3;
    } else if (state == STATE_OPTIONS) {
        out[0] = {36, 58,  248, 30, MACT_TOGGLE_LANG};
        out[1] = {36, 94,  248, 30, MACT_TOGGLE_SOUND};
        out[2] = {36, 130, 248, 30, MACT_TOGGLE_MINIMAP};
        out[3] = {36, 174, 248, 32, MACT_CLOSE_OPTIONS};
        return 4;
    } else if (state == STATE_PAUSED) {
        out[0] = {44, 60,  232, 30, MACT_RESUME};
        out[1] = {44, 96,  232, 30, MACT_OPEN_OPTIONS};
        out[2] = {44, 132, 232, 30, MACT_RESTART};
        out[3] = {44, 168, 232, 30, MACT_MAIN_MENU};
        return 4;
    } else if (state == STATE_GAMEOVER) {
        out[0] = {40, 158, 240, 30, MACT_RESTART};
        out[1] = {40, 194, 240, 30, MACT_MAIN_MENU};
        return 2;
    }
    return 0;
}

} // namespace

bool HUD2D::init() {
    C2D_Prepare();
    m_targetBottom = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    if (!m_targetBottom) return false;
    m_textBuf = C2D_TextBufNew(4096);
    return m_textBuf != nullptr;
}

void HUD2D::shutdown() {
    if (m_textBuf) {
        C2D_TextBufDelete(m_textBuf);
        m_textBuf = nullptr;
    }
}

int HUD2D::getMenuItemCount(GameState state) {
    BtnRect dummy[6];
    return getButtons(state, dummy);
}

MenuAction HUD2D::handleMenuInput(GameState state, const InputState& in, int& menuIndex,
                                  bool fromPause, bool& touchTriggered) {
    (void)fromPause;
    touchTriggered = false;
    BtnRect btns[6];
    int n = getButtons(state, btns);
    if (n == 0) return MACT_NONE;

    if (menuIndex < 0) menuIndex = 0;
    if (menuIndex >= n) menuIndex = n - 1;

    if (in.navUp || in.navLeft) {
        menuIndex = (menuIndex - 1 + n) % n;
    } else if (in.navDown || in.navRight) {
        menuIndex = (menuIndex + 1) % n;
    }

    if (in.touchJustDown) {
        for (int i = 0; i < n; i++) {
            const auto& b = btns[i];
            if (in.touchX >= b.x && in.touchX <= b.x + b.w &&
                in.touchY >= b.y && in.touchY <= b.y + b.h) {
                menuIndex = i;
                touchTriggered = true;
                return b.act;
            }
        }
    }

    if (in.backJustPressed) {
        if (state == STATE_OPTIONS) return MACT_CLOSE_OPTIONS;
        if (state == STATE_PAUSED) return MACT_RESUME;
    }
    if (in.pauseJustPressed) {
        if (state == STATE_PAUSED) return MACT_RESUME;
        if (state == STATE_MENU) return MACT_START_GAME;
        if (state == STATE_GAMEOVER) return MACT_RESTART;
    }
    if (in.actionJustPressed) {
        return btns[menuIndex].act;
    }
    return MACT_NONE;
}

void HUD2D::drawRect(float x, float y, float w, float h, u32 color) {
    C2D_DrawRectSolid(x, y, 0.0f, w, h, color);
}

void HUD2D::drawBorderedBox(float x, float y, float w, float h, u32 fill, u32 border, float thick) {
    drawRect(x, y, w, h, border);
    drawRect(x + thick, y + thick, w - thick * 2, h - thick * 2, fill);
}

void HUD2D::drawText(const char* str, float x, float y, float scale, u32 color, u32 flags) {
    C2D_Text t;
    C2D_TextParse(&t, m_textBuf, str);
    C2D_TextOptimize(&t);
    C2D_DrawText(&t, flags | C2D_WithColor, x, y, 0.5f, scale, scale, color);
}

void HUD2D::drawButton(float x, float y, float w, float h, const char* label,
                       bool selected, u32 accentColor) {
    u32 fill = selected ? C2D_Color32(52, 84, 38, 255) : C2D_Color32(22, 34, 20, 255);
    u32 bdr  = selected ? accentColor : C2D_Color32(90, 128, 74, 255);
    u32 txt  = selected ? C2D_Color32(255, 244, 140, 255) : C2D_Color32(220, 232, 210, 255);
    drawBorderedBox(x, y, w, h, fill, bdr, selected ? 2.0f : 1.0f);
    drawText(label, x + w * 0.5f, y + (h - 15.0f) * 0.5f, 0.50f, txt, C2D_AlignCenter);
}

void HUD2D::renderBottomScreen(GameState state, const World& world, const Player& player,
                               const Settings& settings, float slider3D, int menuIndex,
                               bool fromPause) {
    (void)fromPause;
    C2D_TargetClear(m_targetBottom, C2D_Color32(10, 18, 10, 255));
    C2D_Prepare();
    C2D_SceneBegin(m_targetBottom);
    C2D_TextBufClear(m_textBuf);

    // Subtle Atari scanline framing
    for (int y = 0; y < BOT_SCREEN_H; y += 4) {
        drawRect(0, (float)y, BOT_SCREEN_W, 1, C2D_Color32(20, 36, 18, 70));
    }

    switch (state) {
        case STATE_MENU:     renderMenu(settings, menuIndex); break;
        case STATE_OPTIONS:  renderOptions(settings, menuIndex); break;
        case STATE_PLAYING:  renderPlayingHUD(world, player, settings, slider3D); break;
        case STATE_PAUSED:   renderPaused(settings, menuIndex); break;
        case STATE_GAMEOVER: renderGameOver(player, settings, menuIndex); break;
    }

    C2D_Flush();
}

void HUD2D::renderMenu(const Settings& settings, int menuIndex) {
    bool en = (settings.lang == LANG_EN);
    drawBorderedBox(10, 10, 300, 220, C2D_Color32(16, 26, 14, 240), C2D_Color32(248, 216, 32, 255), 2.0f);

    drawText("PITFALL! 3DS", 160, 18, 0.85f, C2D_Color32(248, 216, 32, 255), C2D_AlignCenter);
    drawText(en ? "NINTENDO 3DS VOXEL EDITION" : "EDICAO VOXEL NINTENDO 3DS",
             160, 44, 0.40f, C2D_Color32(125, 216, 125, 255), C2D_AlignCenter);

    char rec[48];
    snprintf(rec, sizeof(rec), en ? "HIGH SCORE: %06u" : "RECORDE: %06u", (unsigned)settings.highScore);
    drawText(rec, 160, 62, 0.45f, C2D_Color32(255, 244, 160, 255), C2D_AlignCenter);

    drawBorderedBox(24, 80, 272, 34, C2D_Color32(8, 16, 8, 255), C2D_Color32(72, 140, 56, 255), 1.0f);
    drawText(en ? "Pad/D-Pad: Move | A/B: Jump/Vine | X/L: Turn"
                : "Pad/D-Pad: Mover | A/B: Pulo/Cipo | X/L: Virar",
             160, 84, 0.34f, C2D_Color32(200, 230, 190, 255), C2D_AlignCenter);
    drawText(en ? "Y: Minimap | R: Peek | START: Pause | SEL: Mute"
                : "Y: Minimapa | R: Olhar | START: Pausa | SEL: Som",
             160, 97, 0.34f, C2D_Color32(180, 215, 175, 255), C2D_AlignCenter);

    u32 gold = C2D_Color32(248, 216, 32, 255);
    drawButton(40, 120, 240, 28, en ? "START EXPEDITION" : "INICIAR EXPEDICAO", menuIndex == 0, gold);
    drawButton(40, 154, 240, 28, en ? "OPTIONS" : "OPCOES", menuIndex == 1, gold);
    drawButton(40, 188, 240, 28, en ? "EXIT" : "SAIR", menuIndex == 2, C2D_Color32(230, 90, 70, 255));
}

void HUD2D::renderOptions(const Settings& settings, int menuIndex) {
    bool en = (settings.lang == LANG_EN);
    drawBorderedBox(14, 14, 292, 212, C2D_Color32(16, 26, 14, 245), C2D_Color32(248, 216, 32, 255), 2.0f);
    drawText(en ? "OPTIONS" : "OPCOES", 160, 24, 0.72f, C2D_Color32(248, 216, 32, 255), C2D_AlignCenter);

    u32 gold = C2D_Color32(248, 216, 32, 255);
    drawButton(36, 58,  248, 30, en ? "LANGUAGE: ENGLISH" : "IDIOMA: PORTUGUES", menuIndex == 0, gold);
    drawButton(36, 94,  248, 30,
               settings.soundEnabled ? (en ? "SOUND: ON" : "SOM: LIGADO") : (en ? "SOUND: OFF" : "SOM: DESLIGADO"),
               menuIndex == 1, gold);
    drawButton(36, 130, 248, 30,
               settings.minimapEnabled ? (en ? "MINIMAP: ON" : "MINIMAPA: LIGADO") : (en ? "MINIMAP: OFF" : "MINIMAPA: DESLIGADO"),
               menuIndex == 2, gold);
    drawButton(36, 174, 248, 32, en ? "BACK" : "VOLTAR", menuIndex == 3, C2D_Color32(125, 216, 125, 255));
}

void HUD2D::renderPaused(const Settings& settings, int menuIndex) {
    bool en = (settings.lang == LANG_EN);
    drawBorderedBox(22, 18, 276, 204, C2D_Color32(14, 24, 14, 245), C2D_Color32(248, 216, 32, 255), 2.0f);
    drawText(en ? "PAUSED" : "PAUSA", 160, 28, 0.75f, C2D_Color32(248, 216, 32, 255), C2D_AlignCenter);

    u32 gold = C2D_Color32(248, 216, 32, 255);
    drawButton(44, 60,  232, 30, en ? "RESUME" : "CONTINUAR", menuIndex == 0, gold);
    drawButton(44, 96,  232, 30, en ? "OPTIONS" : "OPCOES", menuIndex == 1, gold);
    drawButton(44, 132, 232, 30, en ? "RESTART" : "REINICIAR", menuIndex == 2, gold);
    drawButton(44, 168, 232, 30, en ? "MAIN MENU" : "MENU PRINCIPAL", menuIndex == 3, C2D_Color32(230, 120, 90, 255));
}

void HUD2D::renderGameOver(const Player& player, const Settings& settings, int menuIndex) {
    bool en = (settings.lang == LANG_EN);
    drawBorderedBox(12, 10, 296, 220, C2D_Color32(24, 12, 12, 248), C2D_Color32(240, 68, 52, 255), 2.0f);

    drawText(en ? "GAME OVER" : "FIM DE JOGO", 160, 18, 0.78f, C2D_Color32(255, 86, 66, 255), C2D_AlignCenter);
    drawText(deathReasonText(player.deathReason, settings.lang), 160, 44, 0.42f,
             C2D_Color32(255, 220, 200, 255), C2D_AlignCenter);

    if (player.newRecord) {
        drawText(en ? "* NEW HIGH SCORE! *" : "* NOVO RECORDE! *",
                 160, 60, 0.48f, C2D_Color32(255, 230, 60, 255), C2D_AlignCenter);
    }

    drawBorderedBox(30, 78, 260, 72, C2D_Color32(12, 12, 12, 255), C2D_Color32(160, 90, 60, 255), 1.0f);
    char buf[64];
    int curRoom = screenRoom((int)floorf(-player.z / SCREEN_LENGTH));
    snprintf(buf, sizeof(buf), en ? "FINAL SCORE: %06d" : "PONTOS:      %06d", (int)(player.score > 0 ? player.score : 0));
    drawText(buf, 44, 84, 0.44f, C2D_Color32(255, 255, 255, 255));
    snprintf(buf, sizeof(buf), en ? "SCREEN:      %03d" : "TELA:        %03d", curRoom);
    drawText(buf, 44, 100, 0.44f, C2D_Color32(170, 235, 170, 255));
    snprintf(buf, sizeof(buf), en ? "TREASURES:   %d / 32" : "TESOUROS:    %d / 32", (int)player.treasuresCollected);
    drawText(buf, 44, 116, 0.44f, C2D_Color32(248, 216, 32, 255));
    snprintf(buf, sizeof(buf), en ? "HIGH SCORE:  %06u" : "RECORDE:     %06u", (unsigned)settings.highScore);
    drawText(buf, 44, 132, 0.44f, C2D_Color32(255, 235, 140, 255));

    u32 gold = C2D_Color32(248, 216, 32, 255);
    drawButton(40, 158, 240, 30, en ? "TRY AGAIN" : "TENTAR NOVAMENTE", menuIndex == 0, gold);
    drawButton(40, 194, 240, 30, en ? "MAIN MENU" : "MENU INICIAL", menuIndex == 1, C2D_Color32(125, 216, 125, 255));
}

void HUD2D::renderPlayingHUD(const World& world, const Player& player,
                             const Settings& settings, float slider3D) {
    bool en = (settings.lang == LANG_EN);
    int curScreen = (int)floorf(-player.z / SCREEN_LENGTH);
    int phase = screenRoom(curScreen);
    u32 gold  = C2D_Color32(248, 216, 32, 255);
    u32 white = C2D_Color32(245, 248, 240, 255);
    u32 green = C2D_Color32(125, 216, 125, 255);
    u32 bg    = C2D_Color32(16, 28, 16, 255);
    u32 bdr   = C2D_Color32(72, 136, 56, 255);

    // Row 1: SCORE | TIME | LIVES | RECORD
    drawBorderedBox(8, 8, 76, 40, bg, bdr);
    drawText(en ? "SCORE" : "PONTOS", 46, 11, 0.34f, gold, C2D_AlignCenter);
    char sBuf[16];
    snprintf(sBuf, sizeof(sBuf), "%06d", (int)(player.score > 0 ? player.score : 0));
    drawText(sBuf, 46, 26, 0.50f, white, C2D_AlignCenter);

    drawBorderedBox(88, 8, 68, 40, bg, bdr);
    drawText(en ? "TIME" : "TEMPO", 122, 11, 0.34f, gold, C2D_AlignCenter);
    int totalSec = (int)ceilf(maxf(0.0f, player.timeRemaining));
    char tBuf[16];
    snprintf(tBuf, sizeof(tBuf), "%02d:%02d", totalSec / 60, totalSec % 60);
    u32 timeCol = (totalSec < 60) ? C2D_Color32(255, 90, 70, 255) : white;
    drawText(tBuf, 122, 26, 0.50f, timeCol, C2D_AlignCenter);

    drawBorderedBox(160, 8, 68, 40, bg, bdr);
    drawText(en ? "LIVES" : "VIDAS", 194, 11, 0.34f, gold, C2D_AlignCenter);
    for (int i = 0; i < player.lives && i < 3; i++) {
        float lx = 176.0f + i * 18.0f;
        float ly = 41.0f;
        C2D_DrawTriangle(lx, ly - 12.0f, gold, lx - 6.0f, ly, gold, lx + 6.0f, ly, gold, 0.5f);
    }

    drawBorderedBox(232, 8, 80, 40, bg, bdr);
    drawText(en ? "RECORD" : "RECORDE", 272, 11, 0.34f, gold, C2D_AlignCenter);
    char rBuf[16];
    snprintf(rBuf, sizeof(rBuf), "%06u", (unsigned)settings.highScore);
    drawText(rBuf, 272, 26, 0.50f, C2D_Color32(255, 240, 150, 255), C2D_AlignCenter);

    // Row 2: SCREEN + Compass | TREASURES | 3D Depth
    drawBorderedBox(8, 54, 108, 38, bg, bdr);
    drawText(en ? "SCREEN" : "TELA", 44, 57, 0.34f, gold, C2D_AlignCenter);
    char scrBuf[16];
    snprintf(scrBuf, sizeof(scrBuf), "%03d", phase);
    drawText(scrBuf, 44, 70, 0.56f, white, C2D_AlignCenter);
    bool north = (player.targetRotY == 0.0f);
    u32 upCol = north ? green : C2D_Color32(80, 92, 80, 255);
    u32 dnCol = north ? C2D_Color32(80, 92, 80, 255) : green;
    C2D_DrawTriangle(94, 60, upCol, 87, 71, upCol, 101, 71, upCol, 0.5f);
    C2D_DrawTriangle(94, 87, dnCol, 87, 76, dnCol, 101, 76, dnCol, 0.5f);

    drawBorderedBox(122, 54, 96, 38, bg, bdr);
    drawText(en ? "TREASURES" : "TESOUROS", 170, 57, 0.34f, gold, C2D_AlignCenter);
    char trBuf[20];
    snprintf(trBuf, sizeof(trBuf), "%d / 32", (int)player.treasuresCollected);
    drawText(trBuf, 170, 70, 0.52f, C2D_Color32(80, 235, 250, 255), C2D_AlignCenter);

    drawBorderedBox(224, 54, 88, 38, bg, bdr);
    drawText("3D / SFX", 268, 57, 0.34f, gold, C2D_AlignCenter);
    char dBuf[24];
    if (slider3D > 0.02f) {
        snprintf(dBuf, sizeof(dBuf), "3D %d%% %s", (int)(slider3D * 100.0f), settings.soundEnabled ? "♪" : "X");
    } else {
        snprintf(dBuf, sizeof(dBuf), "2D  %s", settings.soundEnabled ? "SFX" : "MUTE");
    }
    drawText(dBuf, 268, 71, 0.42f, green, C2D_AlignCenter);

    // Dynamic status / alert strip (y = 98..126)
    bool showRearLog = world.nearestLogThreat.active &&
                       world.nearestLogThreat.screenIndex == curScreen &&
                       !player.inTunnel && player.climbing == 0 && player.attachedVineIdx < 0 &&
                       player.targetRotY != 0.0f &&
                       world.nearestLogThreat.logZ < player.z &&
                       world.nearestLogThreat.t <= 3.6f;

    if (showRearLog) {
        float progress = clampf(1.0f - (world.nearestLogThreat.t / 3.6f), 0.0f, 1.0f);
        drawBorderedBox(12, 98, 296, 26, C2D_Color32(28, 20, 8, 255), gold, 1.5f);
        float maxW = 286.0f;
        float barW = 24.0f + progress * (maxW - 24.0f);
        float bx = 160.0f - barW * 0.5f;
        drawRect(bx, 103, barW, 16, gold);
        for (float sx = bx; sx < bx + barW - 4.0f; sx += 16.0f) {
            drawRect(sx, 103, 7, 16, C2D_Color32(20, 20, 20, 255));
        }
        drawText(en ? "LOG BEHIND!" : "TRONCO ATRAS!", 160, 104, 0.40f,
                 C2D_Color32(255, 40, 40, 255), C2D_AlignCenter);
    }

    // Sonar Minimap or Underground Corridor Radar (y = 132..212)
    if (settings.minimapEnabled) {
        if (player.inTunnel || player.climbing != 0) {
            drawTunnelRadar(20, 132, 280, 76, world, player, curScreen, settings.lang);
        } else {
            drawMinimap(20, 132, 280, 76, world, player, curScreen);
        }
    } else {
        drawBorderedBox(20, 132, 280, 76, C2D_Color32(12, 20, 12, 220), C2D_Color32(44, 72, 40, 255));
        drawText(en ? "MINIMAP OFF ([Y] TO ENABLE)" : "MINIMAPA DESLIGADO ([Y] P/ ATIVAR)",
                 160, 162, 0.40f, C2D_Color32(110, 140, 100, 255), C2D_AlignCenter);
    }

    // Footer control hint strip
    drawRect(0, 218, BOT_SCREEN_W, 22, C2D_Color32(14, 24, 14, 255));
    drawText(en ? "A/B:Jump  X/L:Turn  R:Peek  Y:Map  START:Pause"
                : "A/B:Pulo  X/L:Virar  R:Olhar  Y:Mapa  START:Pausa",
             160, 222, 0.34f, C2D_Color32(160, 195, 150, 255), C2D_AlignCenter);
}

void HUD2D::drawMinimap(float x, float y, float w, float h,
                        const World& world, const Player& player, int screenIndex) {
    float startZ = -screenIndex * SCREEN_LENGTH;
    float groundY = y + 52.0f;

    auto zx = [&](float z) -> float {
        float f = clampf((startZ - z) / SCREEN_LENGTH, 0.0f, 1.0f);
        return x + f * w;
    };

    // Phosphor green radar box
    drawBorderedBox(x, y, w, h, C2D_Color32(2, 32, 8, 220), C2D_Color32(80, 255, 120, 230), 1.0f);
    drawRect(x, groundY, w, 2.0f, C2D_Color32(120, 255, 150, 240));

    // Pits / water / tar / ladders
    for (const auto& haz : world.hazards) {
        if (!haz.active || haz.screenIndex != screenIndex) continue;
        if (haz.type == HAZ_TARPIT || haz.type == HAZ_WATER) {
            float x0 = zx(haz.maxZ), x1 = zx(haz.minZ);
            u32 c = (haz.type == HAZ_WATER) ? C2D_Color32(40, 140, 255, 240) : C2D_Color32(20, 20, 20, 250);
            drawRect(x0, groundY - 3, maxf(2.0f, x1 - x0), 8, c);
        } else if (haz.type == HAZ_LADDER_SHAFT) {
            float x0 = zx(haz.maxZ), x1 = zx(haz.minZ);
            drawRect(x0, groundY - 3, maxf(2.0f, x1 - x0), 8, C2D_Color32(0, 0, 0, 255));
            if (haz.hasLadder) {
                float lx = zx(haz.centerZ);
                float top = groundY + 5.0f;
                float hgt = (y + h) - groundY - 6.0f;
                u32 wc = C2D_Color32(255, 255, 255, 250);
                drawRect(lx - 3, top, 2, hgt, wc);
                drawRect(lx + 1, top, 2, hgt, wc);
                for (float ry = top + 3; ry < top + hgt - 1; ry += 4.0f) {
                    drawRect(lx - 3, ry, 6, 1, wc);
                }
            }
        }
    }

    // Opening quicksand
    for (const auto& pit : world.openingPits) {
        if (!pit.active || pit.screenIndex != screenIndex) continue;
        float sum = 0.0f;
        for (int s = 0; s < ModelLibrary::QS_SEGMENTS; s++) sum += pit.segs[s].openAmount;
        float openFrac = sum / (float)ModelLibrary::QS_SEGMENTS;
        float fullW = fabsf(zx(pit.z - pit.radius) - zx(pit.z + pit.radius));
        float ow = fullW * openFrac;
        if (ow >= 1.0f) {
            drawRect(zx(pit.z) - ow * 0.5f, groundY - 3, ow, 8, C2D_Color32(0, 0, 0, 250));
        }
    }

    // Treasures
    for (const auto& tr : world.treasures) {
        if (!tr.active || tr.collected || tr.screenIndex != screenIndex) continue;
        drawRect(zx(tr.z) - 2, groundY - 11, 4, 4, C2D_Color32(255, 235, 60, 255));
    }

    // Vines
    for (const auto& v : world.vines) {
        if (!v.active || v.screenIndex != screenIndex) continue;
        float ax = zx(v.centerZ);
        float tipY, tipZ;
        v.getTipWorld(tipY, tipZ);
        float tx = zx(tipZ);
        float handLift = maxf(0.0f, tipY - EYE_HEIGHT) * 9.0f;
        float ty = groundY - 2.0f - handLift - 14.0f;
        C2D_DrawLine(ax, y + 1.0f, C2D_Color32(140, 255, 170, 220),
                     tx, ty, C2D_Color32(200, 255, 210, 240), 1.5f, 0.5f);
        drawRect(tx - 1.5f, ty - 1.5f, 3, 3, C2D_Color32(210, 255, 220, 255));
    }

    // Crocodiles
    for (const auto& c : world.crocs) {
        if (!c.active || c.screenIndex != screenIndex) continue;
        float cx = zx(c.z);
        u32 cc = c.isOpen ? C2D_Color32(255, 60, 40, 255) : C2D_Color32(80, 220, 100, 255);
        drawRect(cx - 6, groundY - 7, 12, 5, cc);
        if (c.isOpen) drawRect(cx + 5, groundY - 9, 4, 7, cc);
    }

    // Logs, fires, snakes
    for (const auto& haz : world.hazards) {
        if (!haz.active || haz.screenIndex != screenIndex) continue;
        if (haz.type == HAZ_LOG) {
            drawRect(zx(haz.z) - 4, groundY - 9, 8, 8, C2D_Color32(170, 110, 50, 255));
        } else if (haz.type == HAZ_ROLLING_LOG && haz.poolIdx >= 0) {
            const auto& rl = world.rollingLogs[haz.poolIdx];
            if (rl.visible) {
                C2D_DrawCircleSolid(zx(rl.z), groundY - 6, 0.5f, 4.5f, C2D_Color32(255, 180, 80, 255));
            }
        } else if (haz.type == HAZ_FIRE) {
            drawRect(zx(haz.z) - 2, groundY - 12, 4, 11, C2D_Color32(255, 140, 30, 255));
        } else if (haz.type == HAZ_SNAKE) {
            drawRect(zx(haz.z) - 3, groundY - 6, 6, 5, C2D_Color32(255, 60, 60, 255));
        }
    }

    // Harry marker
    float hx = zx(player.z);
    float lift = maxf(0.0f, player.y) * 9.0f;
    float bodyH = 14.0f;
    float topY = groundY - 2.0f - lift - bodyH;
    u32 white = C2D_Color32(255, 255, 255, 255);
    drawRect(hx - 1.5f, topY, 3, bodyH, white);
    drawRect(hx - 1.5f, topY - 4, 3, 3, white);
    bool ahead = (player.targetRotY == 0.0f);
    drawRect(ahead ? hx + 2 : hx - 4, topY + 4, 2, 2, white);
}

void HUD2D::drawTunnelRadar(float x, float y, float w, float h,
                            const World& world, const Player& player, int screenIndex, Lang lang) {
    (void)lang;
    float startZ = -screenIndex * SCREEN_LENGTH;
    float endZ = startZ - SCREEN_LENGTH;
    float ceilY = y + 10.0f;
    float floorY = y + 62.0f;

    auto zx = [&](float z) -> float {
        float f = clampf((startZ - z) / SCREEN_LENGTH, 0.0f, 1.0f);
        return (x + 6.0f) + f * (w - 12.0f);
    };

    // Cave radar box for the current screen only
    drawBorderedBox(x, y, w, h, C2D_Color32(26, 16, 8, 235), C2D_Color32(220, 145, 70, 240), 1.0f);

    // Ceiling & floor bands
    drawRect(x + 1.0f, ceilY, w - 2.0f, 6.0f, C2D_Color32(72, 48, 28, 255));
    drawRect(x + 1.0f, floorY, w - 2.0f, 4.0f, C2D_Color32(140, 96, 52, 255));

    // Open ceiling shafts & visible ladders in the current screen
    for (const auto& haz : world.hazards) {
        if (!haz.active || haz.type != HAZ_LADDER_SHAFT || haz.screenIndex != screenIndex) continue;
        if (!haz.plugVisible) {
            float sx0 = zx(haz.maxZ);
            float sx1 = zx(haz.minZ);
            drawRect(sx0, y + 2.0f, maxf(4.0f, sx1 - sx0), (ceilY + 6.0f) - (y + 2.0f),
                     C2D_Color32(8, 5, 3, 255));
        }
        if (haz.hasLadder && haz.ladderVisible) {
            float lx = zx(haz.centerZ);
            float top = y + 2.0f;
            float lHgt = floorY - top;
            u32 wc = C2D_Color32(245, 240, 225, 255);
            drawRect(lx - 3.0f, top, 2.0f, lHgt, wc);
            drawRect(lx + 1.0f, top, 2.0f, lHgt, wc);
            for (float ry = top + 3.0f; ry < floorY - 1.0f; ry += 5.0f) {
                drawRect(lx - 3.0f, ry, 6.0f, 1.0f, wc);
            }
        }
    }

    // Brick walls intersecting the current screen
    for (const auto& wl : world.tunnelWalls) {
        if (!wl.active || wl.z < endZ - 1.5f || wl.z > startZ + 1.5f) continue;
        float wx = zx(wl.z);
        float wallTop = ceilY + 6.0f;
        float wallH = floorY - wallTop;
        drawRect(wx - 3.0f, wallTop, 6.0f, wallH, C2D_Color32(195, 72, 48, 255));
        for (float my = wallTop + 5.0f; my < floorY - 1.0f; my += 6.0f) {
            drawRect(wx - 3.0f, my, 6.0f, 1.0f, C2D_Color32(220, 200, 175, 255));
        }
    }

    // Moving scorpions in the current screen (tunnel scorpions use screenIndex == -1)
    for (const auto& haz : world.hazards) {
        if (!haz.active || haz.type != HAZ_SCORPION || haz.z < endZ || haz.z > startZ) continue;
        float sx = zx(haz.z);
        bool movingRight = (haz.rotY >= 1.5f);
        drawRect(sx - 4.0f, floorY - 5.0f, 8.0f, 4.0f, C2D_Color32(255, 65, 35, 255));
        // Cyan eye dot on the leading side
        float eyeX = movingRight ? (sx + 2.0f) : (sx - 4.0f);
        drawRect(eyeX, floorY - 4.0f, 2.0f, 2.0f, C2D_Color32(0, 255, 255, 255));
        // Raised tail & bright yellow stinger on the trailing side
        float tailX = movingRight ? (sx - 4.0f) : (sx + 2.0f);
        drawRect(tailX, floorY - 10.0f, 2.0f, 5.0f, C2D_Color32(255, 65, 35, 255));
        drawRect(movingRight ? (tailX + 1.0f) : (tailX - 1.0f), floorY - 11.0f, 2.0f, 2.0f,
                 C2D_Color32(255, 235, 40, 255));
    }

    // Harry marker with vertical lift for jumping / climbing
    float hx = zx(player.z);
    float lift = maxf(0.0f, player.y - TUNNEL_FLOOR_Y) * 8.0f;
    float bodyH = 14.0f;
    float topY = clampf(floorY - 2.0f - lift - bodyH, y + 12.0f, floorY - 2.0f - bodyH);
    u32 white = C2D_Color32(255, 255, 255, 255);
    drawRect(hx - 1.5f, topY, 3.0f, bodyH, white);
    drawRect(hx - 1.5f, topY - 4.0f, 3.0f, 3.0f, white);
    bool ahead = (player.targetRotY == 0.0f);
    drawRect(ahead ? (hx + 2.0f) : (hx - 4.0f), topY + 4.0f, 2.0f, 2.0f, white);
}
