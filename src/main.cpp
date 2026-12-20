#include <M5Unified.h>
#include <Preferences.h>

Preferences prefs;

// ---------- SKINS ----------
enum Rarity { COMMON, UNCOMMON, RARE, EPIC, LEGENDARY };
const char* rarityNames[] = {"Common","Uncommon","Rare","Epic","Legendary"};

uint16_t rarityColor(Rarity r) {
    switch(r) {
        case COMMON:    return 0xC618;
        case UNCOMMON:  return TFT_BLUE;
        case RARE:      return TFT_PURPLE;
        case EPIC:      return TFT_PINK;
        case LEGENDARY: return TFT_GOLD;
    }
    return TFT_WHITE;
}

struct Skin { const char* name; Rarity rarity; };
Skin allSkins[] = {
    {"P250 Sand Dune",      COMMON},
    {"Nova Walnut",         COMMON},
    {"USP Kill Confirmed",  UNCOMMON},
    {"MP9 Storm",           UNCOMMON},
    {"AK-47 Redline",       RARE},
    {"Glock Fade",          RARE},
    {"M4A4 Asiimov",        EPIC},
    {"Desert Eagle Blaze",  EPIC},
    {"AWP Dragon Lore",     LEGENDARY},
    {"Karambit Doppler",    LEGENDARY},
};
const int SKIN_COUNT = 10;

// ---------- CASES ----------
struct CaseData {
    const char* name;
    int cost;
    int pool[5];
    int weights[5];
};
CaseData cases[] = {
    {"Starter Case", 100, {0,1,2,4,5}, {40,30,20,8,2}},
    {"Premium Case", 250, {2,3,4,6,8}, {35,25,25,10,5}},
    {"Elite Case",   500, {4,6,7,8,9}, {30,25,22,15,8}},
};
const int CASE_COUNT = 3;

// ---------- ENEMIES & MAPS ----------
struct Enemy { const char* name; int hp; int dmg; int accuracy; };

Enemy dustEnemies[] = {
    {"Bot Alpha", 50, 8, 60},
    {"Bot Beta",  60,10, 65},
    {"Bot Gamma", 70,10, 70}
};
Enemy mirageEnemies[] = {
    {"Bot Delta",   60,10, 65},
    {"Bot Epsilon", 70,12, 70},
    {"Bot Zeta",    80,12, 75},
    {"Bot Eta",     90,14, 75}
};
Enemy infernoEnemies[] = {
    {"Bot Theta",  70,12, 70},
    {"Bot Iota",   80,14, 75},
    {"Bot Kappa",  90,16, 75},
    {"Bot Lambda",100,18, 80},
    {"Bot Mu",    120,20, 80}
};

struct MapData { const char* name; Enemy* enemies; int count; int reward; };
MapData maps[] = {
    {"Dust II",  dustEnemies,   3, 200},
    {"Mirage",   mirageEnemies, 4, 350},
    {"Inferno",  infernoEnemies,5, 500},
};
const int MAP_COUNT = 3;

// ---------- STATE ----------
enum Screen {
    SCREEN_MENU, SCREEN_CASES, SCREEN_OPENING,
    SCREEN_INVENTORY, SCREEN_MAPS, SCREEN_BATTLE,
    SCREEN_VICTORY, SCREEN_DEFEAT
};
Screen current = SCREEN_MENU;

int menuSel = 0, caseSel = 0, mapSel = 0, invScroll = 0;
int playerCredits = 500;
int playerHP = 100;
int inventory[20] = {0};
int invCount = 0;
int currentMap = 0, currentEnemyIdx = 0, enemyHP = 0;
bool healedThisBattle = false;
int openResult = 0, lastOpenSlot = -1;
unsigned long openStart = 0;
bool openDone = false;

// ---------- FORWARD DECLARATIONS ----------
void drawBattle();       // ← нужно, т.к. вызывается из startBattle() ниже
void drawCases();
void drawInventory();
void drawMaps();
void drawMenu();

// ---------- PERSISTENCE ----------
void loadState() {
    prefs.begin("cs2", true);
    playerCredits = prefs.getInt("credits", 500);
    invCount = prefs.getInt("invCount", 0);
    if(invCount > 20) invCount = 20;
    if(invCount < 0) invCount = 0;
    for(int i = 0; i < invCount; i++) {
        char key[8]; snprintf(key, sizeof(key), "inv%d", i);
        inventory[i] = prefs.getInt(key, 0);
    }
    prefs.end();
}

void saveState() {
    prefs.begin("cs2", false);
    prefs.putInt("credits", playerCredits);
    prefs.putInt("invCount", invCount);
    for(int i = 0; i < invCount; i++) {
        char key[8]; snprintf(key, sizeof(key), "inv%d", i);
        prefs.putInt(key, inventory[i]);
    }
    prefs.end();
}

// Всегда сохраняем и кредиты, и инвентарь вместе (атомарно)
void addToInventory(int skinIdx) {
    if(invCount < 20) {
        inventory[invCount++] = skinIdx;
    }
    saveState();
}

// ---------- DRAW HELPERS ----------
void drawHeader(const char* title) {
    M5.Display.fillRect(0, 0, 240, 16, 0x2104);
    M5.Display.setTextColor(TFT_WHITE);
    M5.Display.setTextSize(1);
    M5.Display.setCursor(4, 4);
    M5.Display.print(title);
    M5.Display.setTextColor(TFT_GREEN);
    M5.Display.setCursor(180, 4);
    M5.Display.printf("$%d", playerCredits);
}

void drawFooter(const char* left, const char* right) {
    M5.Display.setTextColor(TFT_YELLOW);
    M5.Display.setTextSize(1);
    M5.Display.setCursor(4, 122);
    M5.Display.print(left);
    if(right) {
        M5.Display.setCursor(160, 122);
        M5.Display.print(right);
    }
}

// ---------- MENU ----------
void drawMenu() {
    M5.Display.clear(TFT_BLACK);
    M5.Display.setTextColor(TFT_RED);
    M5.Display.setTextSize(2);
    M5.Display.setCursor(60, 8);
    M5.Display.print("CS2 Mini");

    M5.Display.setTextSize(1);
    const char* items[] = {"Cases", "Inventory", "Maps"};
    for(int i = 0; i < 3; i++) {
        int y = 50 + i * 20;
        if(i == menuSel) {
            M5.Display.setTextColor(TFT_YELLOW);
            M5.Display.setCursor(85, y);
            M5.Display.print("> ");
            M5.Display.print(items[i]);
            M5.Display.print(" <");
        } else {
            M5.Display.setTextColor(TFT_WHITE);
            M5.Display.setCursor(85, y);
            M5.Display.print("  ");
            M5.Display.print(items[i]);
        }
    }

    M5.Display.setTextColor(TFT_GREEN);
    M5.Display.setCursor(160, 120);
    M5.Display.printf("$%d", playerCredits);
    M5.Display.setTextColor(TFT_DARKGREY);
    M5.Display.setCursor(4, 120);
    M5.Display.print("A:Cycle B:Select");
}

// ---------- CASES ----------
void drawCases() {
    M5.Display.clear(TFT_BLACK);
    drawHeader("Cases");

    M5.Display.setTextSize(1);
    for(int i = 0; i < CASE_COUNT; i++) {
        int y = 28 + i * 24;
        uint16_t col = (i == caseSel) ? TFT_YELLOW : TFT_WHITE;
        M5.Display.setTextColor(col);
        M5.Display.setCursor(10, y);
        M5.Display.print((i == caseSel) ? "> " : "  ");
        M5.Display.print(cases[i].name);
        M5.Display.setCursor(180, y);
        M5.Display.printf("$%d", cases[i].cost);
        if(i == caseSel) M5.Display.drawRect(5, y-2, 230, 18, TFT_YELLOW);
    }

    int ci = caseSel;
    M5.Display.setTextColor(TFT_DARKGREY);
    M5.Display.setCursor(10, 105);
    M5.Display.printf("Odds: %d/%d/%d/%d/%d%%",
        cases[ci].weights[0], cases[ci].weights[1], cases[ci].weights[2],
        cases[ci].weights[3], cases[ci].weights[4]);

    drawFooter("A:Cycle", "B:Open");
}

int pickSkin(int caseIdx) {
    int total = 0;
    for(int i = 0; i < 5; i++) total += cases[caseIdx].weights[i];
    int r = random(total), acc = 0;
    for(int i = 0; i < 5; i++) {
        acc += cases[caseIdx].weights[i];
        if(r < acc) return cases[caseIdx].pool[i];
    }
    return cases[caseIdx].pool[0];
}

void drawOpeningItem(int skinIdx) {
    M5.Display.fillRect(0, 16, 240, 119, TFT_BLACK);
    Skin s = allSkins[skinIdx];
    uint16_t col = rarityColor(s.rarity);
    M5.Display.drawRect(50, 40, 140, 60, col);
    M5.Display.drawRect(51, 41, 138, 58, col);
    M5.Display.setTextColor(col);
    M5.Display.setTextSize(1);
    M5.Display.setTextDatum(MC_DATUM);
    M5.Display.drawString(s.name, 120, 65);
    M5.Display.drawString(rarityNames[s.rarity], 120, 85);
    M5.Display.setTextDatum(TL_DATUM);
}

// ---------- INVENTORY ----------
void drawInventory() {
    M5.Display.clear(TFT_BLACK);
    drawHeader("Inventory");
    M5.Display.setTextSize(1);
    M5.Display.setTextColor(TFT_WHITE);
    M5.Display.setCursor(4, 18);
    M5.Display.printf("Items: %d/20", invCount);

    if(invCount == 0) {
        M5.Display.setTextColor(TFT_DARKGREY);
        M5.Display.setCursor(70, 60);
        M5.Display.print("Empty...");
    } else {
        for(int i = 0; i < 5 && invScroll + i < invCount; i++) {
            int idx = invScroll + i;
            Skin s = allSkins[inventory[idx]];
            M5.Display.setTextColor(rarityColor(s.rarity));
            M5.Display.setCursor(10, 32 + i * 17);
            M5.Display.printf("%d. %s", idx+1, s.name);
        }
    }
    drawFooter("A:Scroll", "B:Back");
}

// ---------- MAPS ----------
void drawMaps() {
    M5.Display.clear(TFT_BLACK);
    drawHeader("Maps");
    M5.Display.setTextSize(1);
    for(int i = 0; i < MAP_COUNT; i++) {
        int y = 30 + i * 30;
        uint16_t col = (i == mapSel) ? TFT_YELLOW : TFT_WHITE;
        M5.Display.setTextColor(col);
        M5.Display.setCursor(10, y);
        M5.Display.print((i == mapSel) ? "> " : "  ");
        M5.Display.print(maps[i].name);
        M5.Display.setTextColor(TFT_DARKGREY);
        M5.Display.setCursor(10, y + 12);
        M5.Display.printf("   %d bots, reward $%d", maps[i].count, maps[i].reward);
        if(i == mapSel) M5.Display.drawRect(5, y-2, 230, 28, TFT_YELLOW);
    }
    drawFooter("A:Cycle", "B:Play");
}

// ---------- BATTLE ----------
void startBattle() {
    currentMap = mapSel;
    currentEnemyIdx = 0;
    playerHP = 100;
    Enemy* e = &maps[currentMap].enemies[0];
    enemyHP = e->hp;
    healedThisBattle = false;
    current = SCREEN_BATTLE;
    drawBattle();   // forward declaration выше гарантирует компиляцию
}

void drawBattle() {
    M5.Display.clear(TFT_BLACK);
    Enemy* e = &maps[currentMap].enemies[currentEnemyIdx];
    drawHeader(maps[currentMap].name);

    M5.Display.setTextSize(1);
    M5.Display.setTextColor(TFT_WHITE);
    M5.Display.setCursor(6, 22);
    M5.Display.printf("%s  %d/%d", e->name, enemyHP, e->hp);

    M5.Display.drawRect(6, 34, 228, 12, TFT_WHITE);
    int ehp = (enemyHP * 226) / e->hp;
    if(ehp > 0) M5.Display.fillRect(7, 35, ehp, 10, TFT_RED);

    M5.Display.setCursor(6, 55);
    M5.Display.printf("You  %d/100", playerHP);

    M5.Display.drawRect(6, 67, 228, 12, TFT_WHITE);
    int php = (playerHP * 226) / 100;
    if(php > 0) M5.Display.fillRect(7, 68, php, 10, TFT_GREEN);

    M5.Display.setTextColor(TFT_DARKGREY);
    M5.Display.setCursor(6, 88);
    M5.Display.printf("%s | Bot %d/%d",
        maps[currentMap].name, currentEnemyIdx+1, maps[currentMap].count);

    M5.Display.setTextColor(TFT_YELLOW);
    M5.Display.setCursor(6, 108);
    M5.Display.print("A:Shoot (15-30 dmg)");
    M5.Display.setCursor(6, 121);
    if(!healedThisBattle && playerHP < 100) M5.Display.print("B:Heal (+20 HP)");
    else M5.Display.print("B:-- (used)");
}

void enemyAttack() {
    Enemy* e = &maps[currentMap].enemies[currentEnemyIdx];
    if(random(100) < e->accuracy) {
        int dmg = random(e->dmg - 3, e->dmg + 4);
        if(dmg < 1) dmg = 1;
        playerHP -= dmg;
        if(playerHP < 0) playerHP = 0;
    }
}

void drawVictory() {
    M5.Display.clear(0x0200);
    M5.Display.setTextColor(TFT_YELLOW);
    M5.Display.setTextSize(2);
    M5.Display.setCursor(40, 30);
    M5.Display.print("VICTORY!");
    M5.Display.setTextColor(TFT_WHITE);
    M5.Display.setTextSize(1);
    M5.Display.setCursor(20, 70);
    M5.Display.printf("Map %s cleared!", maps[currentMap].name);
    M5.Display.setCursor(20, 90);
    M5.Display.printf("Reward: +$%d", maps[currentMap].reward);
    M5.Display.setCursor(20, 115);
    M5.Display.print("Press A to return");
}

void drawDefeat() {
    M5.Display.clear(0x4000);
    M5.Display.setTextColor(TFT_RED);
    M5.Display.setTextSize(2);
    M5.Display.setCursor(60, 30);
    M5.Display.print("DEFEAT");
    M5.Display.setTextColor(TFT_WHITE);
    M5.Display.setTextSize(1);
    M5.Display.setCursor(20, 70);
    M5.Display.print("You were eliminated!");
    M5.Display.setCursor(20, 90);
    M5.Display.printf("Bots killed: %d/%d", currentEnemyIdx, maps[currentMap].count);
    M5.Display.setCursor(20, 115);
    M5.Display.print("Press A to return");
}

// ---------- SETUP / LOOP ----------
void setup() {
    auto cfg = M5.config();
    M5.begin(cfg);
    M5.Display.setRotation(1);
    M5.Display.setBrightness(128);
    randomSeed(esp_random());
    loadState();
    drawMenu();
}

void loop() {
    M5.update();
    bool btnA = M5.BtnA.wasPressed();
    bool btnB = M5.BtnB.wasPressed();

    switch(current) {
        case SCREEN_MENU:
            if(btnA) { menuSel = (menuSel + 1) % 3; drawMenu(); }
            if(btnB) {
                if(menuSel == 0) { caseSel = 0; current = SCREEN_CASES; drawCases(); }
                else if(menuSel == 1) { invScroll = 0; current = SCREEN_INVENTORY; drawInventory(); }
                else { mapSel = 0; current = SCREEN_MAPS; drawMaps(); }
            }
            break;

        case SCREEN_CASES:
            if(btnA) { caseSel = (caseSel + 1) % CASE_COUNT; drawCases(); }
            if(btnB) {
                if(playerCredits >= cases[caseSel].cost) {
                    playerCredits -= cases[caseSel].cost;
                    openResult = pickSkin(caseSel);
                    // saveState() здесь НЕ вызываем — сохраним вместе с инвентарём
                    openStart = millis();
                    openDone = false;
                    lastOpenSlot = -1;
                    current = SCREEN_OPENING;
                } else {
                    M5.Display.fillRect(10, 92, 220, 15, TFT_RED);
                    M5.Display.setTextColor(TFT_WHITE);
                    M5.Display.setCursor(15, 96);
                    M5.Display.print("Not enough credits!");
                }
            }
            break;

        case SCREEN_OPENING: {
            unsigned long elapsed = millis() - openStart;
            if(!openDone) {
                if(elapsed < 1800) {
                    int slot = elapsed / 100;
                    if(slot != lastOpenSlot) {
                        lastOpenSlot = slot;
                        int idx = random(5);
                        drawOpeningItem(cases[caseSel].pool[idx]);
                    }
                } else {
                    drawOpeningItem(openResult);
                    addToInventory(openResult);   // сохраняет и кредиты, и инвентарь
                    openDone = true;
                }
            } else {
                M5.Display.setTextColor(TFT_WHITE);
                M5.Display.setCursor(60, 118);
                M5.Display.print("Press A to continue");
                if(btnA || btnB) { current = SCREEN_CASES; drawCases(); }
            }
            break;
        }

        case SCREEN_INVENTORY:
            if(btnA && invCount > 5) {
                invScroll++;
                if(invScroll > invCount - 5) invScroll = 0;
                drawInventory();
            }
            if(btnB) { current = SCREEN_MENU; drawMenu(); }
            break;

        case SCREEN_MAPS:
            if(btnA) { mapSel = (mapSel + 1) % MAP_COUNT; drawMaps(); }
            if(btnB) { startBattle(); }
            break;

        case SCREEN_BATTLE:
            if(btnA) {
                int dmg = random(15, 31);
                enemyHP -= dmg;
                if(enemyHP <= 0) {
                    enemyHP = 0;
                    currentEnemyIdx++;
                    if(currentEnemyIdx >= maps[currentMap].count) {
                        playerCredits += maps[currentMap].reward;
                        saveState();
                        current = SCREEN_VICTORY;
                        drawVictory();
                    } else {
                        Enemy* e = &maps[currentMap].enemies[currentEnemyIdx];
                        enemyHP = e->hp;
                        healedThisBattle = false;
                        drawBattle();
                    }
                } else {
                    enemyAttack();
                    if(playerHP <= 0) { current = SCREEN_DEFEAT; drawDefeat(); }
                    else drawBattle();
                }
            }
            if(btnB) {
                if(!healedThisBattle && playerHP < 100) {
                    playerHP += 20;
                    if(playerHP > 100) playerHP = 100;
                    healedThisBattle = true;
                    enemyAttack();
                    if(playerHP <= 0) { current = SCREEN_DEFEAT; drawDefeat(); }
                    else drawBattle();
                }
            }
            break;

        case SCREEN_VICTORY:
        case SCREEN_DEFEAT:
            if(btnA || btnB) { current = SCREEN_MAPS; drawMaps(); }
            break;
    }
    delay(20);
}
