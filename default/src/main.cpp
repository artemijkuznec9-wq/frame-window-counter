#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <random>
#include <algorithm>
#include <cmath>
#include <vector>
#include <string>

using namespace geode::prelude;

// ---- LOGIC BEGIN ----------------------------------------------------------
namespace alb {

constexpr int ID_BLOCK = 1;
constexpr int ID_SPIKE = 8;
constexpr int ID_PAD_YELLOW = 35;
constexpr int ID_ORB_YELLOW = 36;
constexpr int ID_PORTAL_CUBE = 12;
constexpr int ID_PORTAL_SHIP = 13;
constexpr int ID_PORTAL_BALL = 47;
constexpr int ID_PORTAL_UFO = 111;
constexpr int ID_PORTAL_WAVE = 660;
constexpr int ID_PORTAL_ROBOT = 745;
constexpr int ID_PORTAL_SPIDER = 1331;
constexpr int ID_SPEED[5] = {200, 201, 202, 203, 1334};
constexpr float SPEED_UNITS[5] = {251.16f, 311.58f, 387.42f, 468.f, 576.f};
constexpr float GROUND_Y = 105.f;  // center of the bottom block row
constexpr float PORTAL_Y = 135.f;  // portals sit on the ground
constexpr int ROWS = 10;           // height of vehicle sections in blocks

enum class Mode { Cube, Ship, Ball, UFO, Wave, Robot, Spider };

struct Diff {
    const char* name;
    float gapMin, gapMax;
    int wSingle, wDouble, wTriple, wBlock, wStep;
    int corridorGap, corridorStep;
    float colSpacing;
};

static const Diff DIFFS[] = {
    {"Easy",          330, 420, 70, 30,  0,  0,  0, 7, 1, 330},
    {"Normal",        270, 360, 40, 40, 10, 10,  0, 6, 1, 300},
    {"Hard",          210, 300, 25, 30, 25, 20,  0, 5, 2, 270},
    {"Harder",        190, 270, 20, 30, 25, 20,  5, 5, 2, 250},
    {"Insane",        180, 240, 15, 25, 30, 25,  5, 4, 3, 230},
    {"Easy Demon",    170, 230, 10, 25, 30, 25, 10, 4, 3, 220},
    {"Medium Demon",  150, 210, 10, 20, 30, 25, 15, 4, 3, 200},
    {"Hard Demon",    130, 190,  5, 20, 35, 25, 15, 3, 3, 190},
    {"Insane Demon",  120, 170,  5, 15, 35, 30, 15, 3, 4, 180},
    {"Extreme Demon", 110, 160,  0, 15, 40, 30, 15, 3, 4, 170},
    {"Silent",         95, 130,  0, 10, 45, 30, 15, 2, 4, 160},
    {"Impossible",     15,  60,  0,  0, 60, 30, 10, 1, 6,  90},
};
constexpr int DIFF_COUNT = 12;

struct Params {
    std::string difficulty = "Normal";
    std::string mode = "Cube";
    std::string speed = "1x";
    std::string music = "Keep";
    int length = 20;
    unsigned seed = 1;
    bool orbs = true, pads = true, steps = true, decor = true;
    int decorDensity = 40;
};

struct Result {
    std::vector<GameObject*> placed;
    float endX = 0.f;
    int music = -1;
    int diffIndex = 1;
    int speedIndex = 1;
    std::string modeText;
};

inline int diffIndexOf(std::string const& n) {
    for (int i = 0; i < DIFF_COUNT; ++i) if (n == DIFFS[i].name) return i;
    return 1;
}
inline int speedIndexOf(std::string const& s) {
    if (s == "0.5x") return 0;
    if (s == "2x") return 2;
    if (s == "3x") return 3;
    if (s == "4x") return 4;
    return 1;
}
inline Mode parseMode(std::string const& s) {
    if (s == "Ship") return Mode::Ship;
    if (s == "Ball") return Mode::Ball;
    if (s == "UFO") return Mode::UFO;
    if (s == "Wave") return Mode::Wave;
    if (s == "Robot") return Mode::Robot;
    if (s == "Spider") return Mode::Spider;
    return Mode::Cube;
}
inline const char* modeName(Mode m) {
    switch (m) {
        case Mode::Ship: return "Ship";
        case Mode::Ball: return "Ball";
        case Mode::UFO: return "UFO";
        case Mode::Wave: return "Wave";
        case Mode::Robot: return "Robot";
        case Mode::Spider: return "Spider";
        default: return "Cube";
    }
}
inline int portalFor(Mode m) {
    switch (m) {
        case Mode::Ship: return ID_PORTAL_SHIP;
        case Mode::Ball: return ID_PORTAL_BALL;
        case Mode::UFO: return ID_PORTAL_UFO;
        case Mode::Wave: return ID_PORTAL_WAVE;
        case Mode::Robot: return ID_PORTAL_ROBOT;
        case Mode::Spider: return ID_PORTAL_SPIDER;
        default: return ID_PORTAL_CUBE;
    }
}
inline bool isCorridor(Mode m) {
    return m == Mode::Ship || m == Mode::Ball || m == Mode::UFO || m == Mode::Wave;
}

struct Builder {
    LevelEditorLayer* lel;
    Params p;
    std::mt19937 rng;
    Diff d;
    float scale = 1.f;
    int speedIdx = 1;
    int rowNow = 3;
    std::vector<GameObject*> placed;

    Builder(LevelEditorLayer* l, Params const& params)
        : lel(l), p(params), rng(params.seed) {
        d = DIFFS[diffIndexOf(p.difficulty)];
        speedIdx = speedIndexOf(p.speed);
        scale = SPEED_UNITS[speedIdx] / SPEED_UNITS[1];
    }

    float rnd(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); }
    int rndInt(int a, int b) { return std::uniform_int_distribution<int>(a, b)(rng); }

    GameObject* put(int id, float x, float y) {
        auto* o = lel->createObject(id, {x, y}, false);
        if (o) placed.push_back(o);
        return o;
    }

    float cubeSection(float x, int count) {
        struct Opt { int w; int kind; };
        std::vector<Opt> opts = {
            {d.wSingle, 0}, {d.wDouble, 1}, {d.wTriple, 2}, {d.wBlock, 3}
        };
        if (p.steps) opts.push_back({d.wStep + 5, 4});
        if (p.pads) opts.push_back({10, 5});
        if (p.orbs) opts.push_back({10, 6});
        int total = 0;
        for (auto& o : opts) total += o.w;
        if (total <= 0) return x;

        for (int i = 0; i < count; ++i) {
            int r = rndInt(0, total - 1);
            int kind = 0;
            for (auto& o : opts) {
                if (r < o.w) { kind = o.kind; break; }
                r -= o.w;
            }
            float width = 30.f;
            switch (kind) {
                case 0:
                    put(ID_SPIKE, x, GROUND_Y);
                    break;
                case 1:
                    put(ID_SPIKE, x, GROUND_Y);
                    put(ID_SPIKE, x + 30.f, GROUND_Y);
                    width = 60.f;
                    break;
                case 2:
                    for (int k = 0; k < 3; ++k) put(ID_SPIKE, x + 30.f * k, GROUND_Y);
                    width = 90.f;
                    break;
                case 3:
                    put(ID_BLOCK, x, GROUND_Y);
                    put(ID_SPIKE, x + 30.f, GROUND_Y);
                    width = 60.f;
                    break;
                case 4: {
                    int h = rndInt(1, 2);
                    int len = rndInt(2, 4);
                    for (int c = 0; c < len; ++c)
                        for (int r2 = 0; r2 < h; ++r2)
                            put(ID_BLOCK, x + 30.f * c, GROUND_Y + 30.f * r2);
                    put(ID_SPIKE, x + 30.f * len + 30.f, GROUND_Y);
                    width = 30.f * len + 60.f;
                    break;
                }
                case 5:
                    put(ID_PAD_YELLOW, x, GROUND_Y - 9.f);
                    for (int k = 0; k < 3; ++k) put(ID_SPIKE, x + 120.f + 30.f * k, GROUND_Y);
                    width = 210.f;
                    break;
                default:
                    put(ID_ORB_YELLOW, x, GROUND_Y + 60.f);
                    for (int k = 0; k < 5; ++k) put(ID_SPIKE, x + 60.f + 30.f * k, GROUND_Y);
                    width = 210.f;
                    break;
            }
            x += width + rnd(d.gapMin, d.gapMax) * scale;
        }
        return x;
    }

    void column(float x, int gapStart, int gapRows) {
        for (int r = 0; r < ROWS; ++r) {
            if (r < gapStart || r >= gapStart + gapRows) put(ID_BLOCK, x, GROUND_Y + 30.f * r);
        }
    }

    float corridorSection(float x, int count, Mode m) {
        int extra = (m == Mode::Wave || m == Mode::UFO) ? 1 : 0;
        int gapRows = std::min(std::max(1, d.corridorGap + extra), ROWS - 1);
        int hi = ROWS - gapRows;
        int step = std::max(1, d.corridorStep - (m == Mode::Wave ? 1 : 0));
        int s = std::clamp(rowNow, 0, hi);

        for (int i = 0; i < count; ++i) {
            if (m == Mode::Ball) {
                bool floorSide = rndInt(0, 1) == 0;
                int h = rndInt(2, 3);
                for (int r = 0; r < ROWS; ++r) {
                    bool block = floorSide ? (r < h) : (r >= ROWS - h);
                    if (block) put(ID_BLOCK, x, GROUND_Y + 30.f * r);
                }
            } else {
                s = std::clamp(s + rndInt(-step, step), 0, hi);
                column(x, s, gapRows);
            }
            x += 30.f + d.colSpacing * scale;
        }
        rowNow = s;
        return x;
    }

    // squeezes a vehicle section down to the ground so the next portal is reachable
    float funnel(float x, Mode m) {
        if (m == Mode::Ball) {
            for (int i = 0; i < 4; ++i) {
                for (int r = 3; r < ROWS; ++r) put(ID_BLOCK, x, GROUND_Y + 30.f * r);
                x += 30.f + 200.f * scale;
            }
            return x;
        }
        int gr = 3;
        int s = std::clamp(rowNow, 0, ROWS - gr);
        for (int i = 0; i < 10; ++i) {
            s = std::max(0, s - 1);
            column(x, s, gr);
            x += 30.f + 150.f * scale;
        }
        for (int i = 0; i < 3; ++i) {
            column(x, 0, gr);
            x += 30.f + 150.f * scale;
        }
        rowNow = 0;
        return x;
    }

    float section(float x, int count, Mode m) {
        return isCorridor(m) ? corridorSection(x, count, m) : cubeSection(x, count);
    }

    float switchMode(float x, Mode from, Mode to) {
        if (isCorridor(from)) x = funnel(x, from);
        put(portalFor(to), x, PORTAL_Y);
        rowNow = 3;
        return x + 300.f * scale;
    }

    float buildMixed(float x, int count, Mode start) {
        static const Mode all[] = {Mode::Cube, Mode::Ship, Mode::Ball, Mode::UFO,
                                   Mode::Wave, Mode::Robot, Mode::Spider};
        Mode cur = start;
        int remaining = count;
        while (remaining > 0) {
            int chunk = std::min(remaining, rndInt(5, 9));
            Mode next = all[rndInt(0, 6)];
            if (next != cur) x = switchMode(x, cur, next);
            x = section(x, chunk, next);
            cur = next;
            remaining -= chunk;
        }
        if (isCorridor(cur)) x = switchMode(x, cur, Mode::Cube);
        return x;
    }

    // hanging block columns far above the playable area (never in the way)
    void decor(float x0, float x1) {
        float top = GROUND_Y + 30.f * (ROWS + 6);
        int n = static_cast<int>((x1 - x0) / 150.f * (p.decorDensity / 100.f));
        for (int i = 0; i < n; ++i) {
            float x = rnd(x0, x1);
            int h = rndInt(2, 7);
            int w = rndInt(1, 2);
            for (int c = 0; c < w; ++c)
                for (int j = 0; j < h; ++j) put(ID_BLOCK, x + 30.f * c, top + 30.f * j);
        }
    }

    Result run(float startX) {
        float x = startX;
        put(ID_SPEED[speedIdx], x, PORTAL_Y);
        x += 60.f;

        bool mixed = (p.mode == "Mixed");
        Mode first = mixed ? Mode::Cube : parseMode(p.mode);
        put(portalFor(first), x, PORTAL_Y);
        x += 300.f * scale;
        rowNow = 3;

        x = mixed ? buildMixed(x, p.length, first) : section(x, p.length, first);
        float endX = x;
        if (p.decor) decor(startX, endX);

        Result res;
        res.placed = placed;
        res.endX = endX;
        res.diffIndex = diffIndexOf(p.difficulty);
        res.speedIndex = speedIdx;
        res.modeText = mixed ? "Mixed" : modeName(first);

        if (p.music == "Random official") {
            res.music = rndInt(0, 21);
        } else if (p.music == "Match difficulty") {
            int di = res.diffIndex;
            if (di <= 2) res.music = rndInt(0, 3);
            else if (di <= 4) res.music = rndInt(4, 8);
            else if (di <= 6) res.music = rndInt(9, 12);
            else if (di <= 9) res.music = rndInt(13, 17);
            else res.music = rndInt(18, 21);
        }
        return res;
    }
};

inline Result runBuild(LevelEditorLayer* lel, Params const& p, float startX) {
    Builder b(lel, p);
    return b.run(startX);
}

}  // namespace alb
// ---- LOGIC END ------------------------------------------------------------

namespace {
    std::vector<std::vector<GameObject*>> g_builds;

    std::vector<std::string> const DIFF_NAMES = {
        "Easy", "Normal", "Hard", "Harder", "Insane", "Easy Demon", "Medium Demon",
        "Hard Demon", "Insane Demon", "Extreme Demon", "Silent", "Impossible"};
    std::vector<std::string> const MODE_NAMES = {
        "Cube", "Ship", "Ball", "UFO", "Wave", "Robot", "Spider", "Mixed"};
    std::vector<std::string> const SPEED_NAMES = {"0.5x", "1x", "2x", "3x", "4x"};

    std::string nextOf(std::vector<std::string> const& list, std::string const& cur) {
        for (size_t i = 0; i < list.size(); ++i) {
            if (list[i] == cur) return list[(i + 1) % list.size()];
        }
        return list.front();
    }
}

class $modify(ALBEditorUI, EditorUI) {
    struct Fields {
        ButtonSprite* diffSpr = nullptr;
        ButtonSprite* modeSpr = nullptr;
        ButtonSprite* speedSpr = nullptr;
    };

    bool init(LevelEditorLayer* layer) {
        if (!EditorUI::init(layer)) return false;
        g_builds.clear();

        auto winSize = CCDirector::get()->getWinSize();
        auto mod = Mod::get();
        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});

        auto makeBtn = [&](std::string const& text, SEL_MenuHandler sel, float y,
                           ButtonSprite** out) {
            auto spr = ButtonSprite::create(text.c_str());
            spr->setScale(0.55f);
            auto btn = CCMenuItemSpriteExtra::create(spr, this, sel);
            btn->setPosition({winSize.width - 62.f, y});
            menu->addChild(btn);
            if (out) *out = spr;
        };

        float y = winSize.height - 70.f;
        makeBtn("Build", menu_selector(ALBEditorUI::onAutoBuild), y, nullptr);
        y -= 30.f;
        makeBtn("Undo", menu_selector(ALBEditorUI::onUndoBuild), y, nullptr);
        y -= 30.f;
        makeBtn("Diff: " + mod->getSettingValue<std::string>("difficulty"),
                menu_selector(ALBEditorUI::onCycleDiff), y, &m_fields->diffSpr);
        y -= 30.f;
        makeBtn("Mode: " + mod->getSettingValue<std::string>("mode"),
                menu_selector(ALBEditorUI::onCycleMode), y, &m_fields->modeSpr);
        y -= 30.f;
        makeBtn("Speed: " + mod->getSettingValue<std::string>("speed"),
                menu_selector(ALBEditorUI::onCycleSpeed), y, &m_fields->speedSpr);

        this->addChild(menu, 100);
        return true;
    }

    void onCycleDiff(CCObject*) {
        auto mod = Mod::get();
        auto next = nextOf(DIFF_NAMES, mod->getSettingValue<std::string>("difficulty"));
        mod->setSettingValue<std::string>("difficulty", next);
        if (m_fields->diffSpr) m_fields->diffSpr->setString(("Diff: " + next).c_str());
    }

    void onCycleMode(CCObject*) {
        auto mod = Mod::get();
        auto next = nextOf(MODE_NAMES, mod->getSettingValue<std::string>("mode"));
        mod->setSettingValue<std::string>("mode", next);
        if (m_fields->modeSpr) m_fields->modeSpr->setString(("Mode: " + next).c_str());
    }

    void onCycleSpeed(CCObject*) {
        auto mod = Mod::get();
        auto next = nextOf(SPEED_NAMES, mod->getSettingValue<std::string>("speed"));
        mod->setSettingValue<std::string>("speed", next);
        if (m_fields->speedSpr) m_fields->speedSpr->setString(("Speed: " + next).c_str());
    }

    void onUndoBuild(CCObject*) {
        auto lel = m_editorLayer;
        if (!lel || g_builds.empty()) {
            Notification::create("Nothing to undo", NotificationIcon::Warning)->show();
            return;
        }
        auto last = g_builds.back();
        g_builds.pop_back();
        int removed = 0;
        for (auto* obj : last) {
            if (lel->m_objects && lel->m_objects->containsObject(obj)) {
                lel->removeObject(obj, true);
                ++removed;
            }
        }
        Notification::create(fmt::format("Removed {} objects", removed),
                             NotificationIcon::Success)->show();
    }

    void onAutoBuild(CCObject*) {
        auto lel = m_editorLayer;
        if (!lel) return;

        auto mod = Mod::get();
        alb::Params p;
        p.difficulty = mod->getSettingValue<std::string>("difficulty");
        p.mode = mod->getSettingValue<std::string>("mode");
        p.speed = mod->getSettingValue<std::string>("speed");
        p.music = mod->getSettingValue<std::string>("music");
        p.length = static_cast<int>(mod->getSettingValue<int64_t>("length"));
        auto seedSetting = mod->getSettingValue<int64_t>("seed");
        p.seed = seedSetting != 0 ? static_cast<unsigned>(seedSetting)
                                  : std::random_device{}();
        p.orbs = mod->getSettingValue<bool>("orbs");
        p.pads = mod->getSettingValue<bool>("pads");
        p.steps = mod->getSettingValue<bool>("steps");
        p.decor = mod->getSettingValue<bool>("decor");
        p.decorDensity = static_cast<int>(mod->getSettingValue<int64_t>("decor-density"));

        // start after the last object in the level
        float startX = 300.f;
        if (lel->m_objects) {
            for (auto* obj : CCArrayExt<GameObject*>(lel->m_objects)) {
                startX = std::max(startX, obj->getPositionX() + 300.f);
            }
        }

        auto res = alb::runBuild(lel, p, startX);
        g_builds.push_back(res.placed);

        std::string musicText = "unchanged";
        if (res.music >= 0 && lel->m_level) {
            lel->m_level->m_audioTrack = res.music;
            lel->m_level->m_songID = 0;
            musicText = fmt::format("official track #{}", res.music);
        }

        float blocks = (res.endX - startX) / 30.f;
        float secs = (res.endX - startX) / alb::SPEED_UNITS[res.speedIndex];
        std::string warn;
        if (p.difficulty == "Impossible") {
            warn = "\n<cr>Impossible: unbeatable by design.</c>";
        } else if (p.difficulty == "Silent") {
            warn = "\n<cy>Silent: extreme, needs near perfect timing.</c>";
        }

        std::string desc = fmt::format(
            "<cg>Mode:</c> {}\n<cg>Difficulty:</c> {}\n<cg>Speed:</c> {}\n"
            "<cg>Objects:</c> {}\n<cg>Length:</c> {:.0f} blocks (~{:.0f} s)\n"
            "<cg>Music:</c> {}{}\n\nVehicle sections are approximate. Test and tune them.",
            res.modeText, p.difficulty, p.speed, res.placed.size(), blocks, secs,
            musicText, warn);
        FLAlertLayer::create("Auto Build", desc, "OK")->show();
    }
};
