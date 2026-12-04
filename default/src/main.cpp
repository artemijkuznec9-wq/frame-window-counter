#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/GJGameLevel.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using namespace geode::prelude;

// ---- LOGIC BEGIN ----------------------------------------------------------
namespace fb {

struct Input {
    int step;
    bool down;
    int button;  // 1 = jump, 2 = left, 3 = right
    bool p2;     // true = second player
};

struct Check {
    int step;
    float x, y;
};

struct Macro {
    int tps = 240;
    std::string level;
    int frames = 0;
    std::vector<Input> inputs;
    std::vector<Check> checks;
};

inline std::string serialize(Macro const& m) {
    std::ostringstream o;
    o << "FMC1\n";
    o << "tps " << m.tps << "\n";
    o << "level " << m.level << "\n";
    o << "frames " << m.frames << "\n";
    for (auto const& i : m.inputs) {
        o << "i " << i.step << " " << (i.down ? 1 : 0) << " " << i.button << " " << (i.p2 ? 1 : 0) << "\n";
    }
    for (auto const& c : m.checks) {
        o << "c " << c.step << " " << c.x << " " << c.y << "\n";
    }
    return o.str();
}

inline bool parseMacro(std::string const& text, Macro& out) {
    std::istringstream in(text);
    std::string line;
    if (!std::getline(in, line)) return false;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line != "FMC1") return false;
    Macro m;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.rfind("tps ", 0) == 0) {
            m.tps = std::atoi(line.c_str() + 4);
        } else if (line.rfind("level ", 0) == 0) {
            m.level = line.substr(6);
        } else if (line.rfind("frames ", 0) == 0) {
            m.frames = std::atoi(line.c_str() + 7);
        } else if (line.rfind("i ", 0) == 0) {
            int s, d, b, p;
            if (std::sscanf(line.c_str(), "i %d %d %d %d", &s, &d, &b, &p) == 4) {
                m.inputs.push_back({s, d != 0, b, p != 0});
            }
        } else if (line.rfind("c ", 0) == 0) {
            int s;
            float x, y;
            if (std::sscanf(line.c_str(), "c %d %f %f", &s, &x, &y) == 3) {
                m.checks.push_back({s, x, y});
            }
        }
    }
    if (m.tps <= 0) m.tps = 240;
    std::stable_sort(m.inputs.begin(), m.inputs.end(),
                     [](Input const& a, Input const& b) { return a.step < b.step; });
    std::stable_sort(m.checks.begin(), m.checks.end(),
                     [](Check const& a, Check const& b) { return a.step < b.step; });
    out = std::move(m);
    return true;
}

inline std::string safeName(std::string const& s) {
    std::string out;
    for (char ch : s) {
        bool ok = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '-';
        char c = ok ? ch : '_';
        if (c == '_' && (out.empty() || out.back() == '_')) continue;  // collapse runs, no leading '_'
        out += c;
    }
    while (!out.empty() && out.back() == '_') out.pop_back();
    if (out.empty()) out = "macro";
    if (out.size() > 40) out.resize(40);
    return out;
}

// ---- recording and replaying ----------------------------------------------

struct Recorder {
    Macro m;
    void input(int step, bool down, int button, bool p2) { m.inputs.push_back({step, down, button, p2}); }
    void check(int step, float x, float y) { m.checks.push_back({step, x, y}); }
};

struct Cursor {
    size_t input = 0;
    size_t check = 0;
};

inline void inputsAt(Macro const& m, Cursor& c, int step, std::vector<Input>& out) {
    out.clear();
    while (c.input < m.inputs.size() && m.inputs[c.input].step <= step) {
        out.push_back(m.inputs[c.input]);
        ++c.input;
    }
}

struct DesyncResult {
    bool checked = false;
    bool bad = false;
    float dist = 0.f;
};

inline DesyncResult checkAt(Macro const& m, Cursor& c, int step, float x, float y, float tol) {
    DesyncResult r;
    while (c.check < m.checks.size() && m.checks[c.check].step < step) ++c.check;
    if (c.check < m.checks.size() && m.checks[c.check].step == step) {
        auto const& ck = m.checks[c.check];
        r.checked = true;
        r.dist = std::sqrt((x - ck.x) * (x - ck.x) + (y - ck.y) * (y - ck.y));
        r.bad = r.dist > tol;
        ++c.check;
    }
    return r;
}

// ---- TPS / FPS detection ---------------------------------------------------

inline int snapTps(double v) {
    static const int common[] = {30, 60, 120, 144, 180, 240, 360, 480, 600, 720, 960, 1000};
    int best = static_cast<int>(std::lround(v));
    double bestErr = 1e9;
    for (int c : common) {
        double err = std::fabs(v - c) / c;
        if (err < bestErr) { bestErr = err; best = c; }
    }
    return bestErr <= 0.08 ? best : static_cast<int>(std::lround(v));
}

struct TpsMeter {
    int steps = 0, frames = 0;
    double elapsed = 0.0;
    int tps = 0;
    int fps = 0;
    void onStep() { ++steps; }
    void onFrame(double dt) {
        ++frames;
        elapsed += dt;
        if (elapsed >= 1.0) {
            tps = snapTps(steps / elapsed);
            fps = static_cast<int>(std::lround(frames / elapsed));
            steps = 0;
            frames = 0;
            elapsed = 0.0;
        }
    }
};

// ---- analysis --------------------------------------------------------------

struct Stats {
    int tps = 240;
    int frames = 0;
    double seconds = 0.0;
    int clicks = 0;
    double avgCps = 0.0;
    int maxCps = 0;
    int minHold = 0;
    int minGap = 0;
    int tight = 0;
    std::array<int, 6> holdBuckets{};
};

inline Stats analyze(Macro const& m) {
    Stats s;
    s.tps = m.tps;
    int lastStep = m.inputs.empty() ? 0 : m.inputs.back().step;
    s.frames = std::max(m.frames, lastStep);
    s.seconds = static_cast<double>(s.frames) / std::max(1, m.tps);

    std::map<std::pair<int, bool>, int> downAt;
    std::vector<int> downs;
    std::vector<int> holds;
    for (auto const& in : m.inputs) {
        auto key = std::make_pair(in.button, in.p2);
        if (in.down) {
            downAt[key] = in.step;
            downs.push_back(in.step);
        } else {
            auto it = downAt.find(key);
            if (it != downAt.end()) {
                holds.push_back(in.step - it->second);
                downAt.erase(it);
            }
        }
    }
    s.clicks = static_cast<int>(downs.size());
    s.avgCps = s.seconds > 0.0 ? s.clicks / s.seconds : 0.0;

    size_t lo = 0;
    for (size_t hi = 0; hi < downs.size(); ++hi) {
        while (downs[hi] - downs[lo] >= m.tps) ++lo;
        s.maxCps = std::max(s.maxCps, static_cast<int>(hi - lo + 1));
    }
    for (size_t i = 1; i < downs.size(); ++i) {
        int gap = downs[i] - downs[i - 1];
        s.minGap = (i == 1) ? gap : std::min(s.minGap, gap);
    }
    int twoFramesAt60 = std::max(1, (m.tps / 60) * 2);
    for (size_t i = 0; i < holds.size(); ++i) {
        int h = holds[i];
        s.minHold = (i == 0) ? h : std::min(s.minHold, h);
        if (h <= twoFramesAt60) ++s.tight;
        double ms = h * 1000.0 / m.tps;
        int b = ms <= 17.0 ? 0 : ms <= 34.0 ? 1 : ms <= 50.0 ? 2 : ms <= 100.0 ? 3 : ms <= 200.0 ? 4 : 5;
        s.holdBuckets[b]++;
    }
    return s;
}

inline std::string statsText(Macro const& m, std::string const& name) {
    Stats s = analyze(m);
    auto ms = [&](int ticks) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%.1f ms", ticks * 1000.0 / std::max(1, s.tps));
        return std::string(buf);
    };
    char line[160];
    std::string t;
    t += "<cy>" + name + "</c>\n";
    if (!m.level.empty()) t += "Level: " + m.level + "\n";
    std::snprintf(line, sizeof(line), "TPS: <cg>%d</c>   Length: %d steps (%.1f s)\n", s.tps, s.frames, s.seconds);
    t += line;
    std::snprintf(line, sizeof(line), "Clicks: <cg>%d</c>   Avg CPS: %.1f   Max CPS: <co>%d</c>\n", s.clicks, s.avgCps, s.maxCps);
    t += line;
    if (s.clicks > 0) {
        t += "Shortest hold: <cy>" + std::to_string(s.minHold) + " steps</c> (" + ms(s.minHold) + ")\n";
        if (s.clicks > 1) t += "Shortest gap: <cy>" + std::to_string(s.minGap) + " steps</c> (" + ms(s.minGap) + ")\n";
        t += "Tight taps (2 frames at 60 FPS or less): <cr>" + std::to_string(s.tight) + "</c>\n";
    }
    static const char* names[] = {"under 17 ms", "17-34 ms", "34-50 ms", "50-100 ms", "100-200 ms", "over 200 ms"};
    int mx = 0;
    for (int v : s.holdBuckets) mx = std::max(mx, v);
    t += "\n<cj>Hold lengths</c>\n";
    for (int i = 0; i < 6; ++i) {
        int len = mx > 0 ? static_cast<int>(std::lround(14.0 * s.holdBuckets[i] / mx)) : 0;
        std::string label = names[i];
        label += std::string(label.size() < 13 ? 13 - label.size() : 0, ' ');
        t += label + std::string(len, '#') + " " + std::to_string(s.holdBuckets[i]) + "\n";
    }
    return t;
}

}  // namespace fb
// ---- LOGIC END ------------------------------------------------------------

namespace {
    enum class BotMode { Idle, Record, Replay };

    struct BotState {
        BotMode mode = BotMode::Idle;
        int step = 0;
        fb::Recorder rec;
        fb::Macro best;
        float bestPct = -1.f;
        fb::Macro play;
        fb::Cursor cursor;
        bool injecting = false;
        bool desynced = false;
        int desyncStep = 0;
        float desyncDist = 0.f;
        bool replayUsed = false;
        fb::TpsMeter meter;
        std::vector<std::string> files;
        int fileIndex = 0;
        std::string levelName;
    };
    BotState g;

    std::filesystem::path macroDir() {
        auto dir = Mod::get()->getSaveDir() / "macros";
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        return dir;
    }

    void refreshFiles() {
        std::string keep = g.files.empty() ? std::string() : g.files[std::min<size_t>(g.fileIndex, g.files.size() - 1)];
        g.files.clear();
        std::error_code ec;
        for (auto const& e : std::filesystem::directory_iterator(macroDir(), ec)) {
            if (e.path().extension() == ".fmc") g.files.push_back(e.path().filename().string());
        }
        std::sort(g.files.begin(), g.files.end(), std::greater<std::string>());
        g.fileIndex = 0;
        for (size_t i = 0; i < g.files.size(); ++i) if (g.files[i] == keep) g.fileIndex = static_cast<int>(i);
    }

    std::string selectedName() {
        if (g.files.empty()) return "(none)";
        return g.files[std::min<size_t>(g.fileIndex, g.files.size() - 1)];
    }

    bool loadMacro(std::string const& file, fb::Macro& out) {
        std::ifstream in(macroDir() / file, std::ios::binary);
        if (!in) return false;
        std::stringstream ss;
        ss << in.rdbuf();
        return fb::parseMacro(ss.str(), out);
    }

    std::string saveMacro(fb::Macro const& m) {
        std::time_t t = std::time(nullptr);
        char stamp[32] = "00000000_000000";
        if (auto* lt = std::localtime(&t)) std::strftime(stamp, sizeof(stamp), "%Y%m%d_%H%M%S", lt);
        std::string name = fb::safeName(m.level) + "_" + stamp + ".fmc";
        std::ofstream out(macroDir() / name, std::ios::binary);
        out << fb::serialize(m);
        return out ? name : std::string();
    }

    bool countTick(bool isHalfTick, bool isLastTick) {
        auto mode = Mod::get()->getSettingValue<std::string>("count-mode");
        if (mode == "All ticks") return true;
        if (mode == "Last ticks") return isLastTick;
        return !isHalfTick;
    }

    // keep the best attempt (the furthest one) and write it to disk
    void finishRecording(bool announce) {
        fb::Macro m = g.best.inputs.empty() ? g.rec.m : g.best;
        if (m.inputs.empty()) {
            if (announce) Notification::create("Nothing recorded", NotificationIcon::Warning)->show();
            return;
        }
        auto name = saveMacro(m);
        if (name.empty()) {
            Notification::create("Could not save the macro", NotificationIcon::Error)->show();
            return;
        }
        refreshFiles();
        for (size_t i = 0; i < g.files.size(); ++i) if (g.files[i] == name) g.fileIndex = static_cast<int>(i);
        Notification::create("Saved " + name, NotificationIcon::Success)->show();
        if (announce) FLAlertLayer::create("Macro saved", fb::statsText(m, name), "OK")->show();
    }
}

class BotHud : public CCNode {
public:
    CCLabelBMFont* label = nullptr;
    float t = 0.f;

    static BotHud* create() {
        auto ret = new BotHud();
        if (ret && ret->init()) { ret->autorelease(); return ret; }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }

    bool init() override {
        if (!CCNode::init()) return false;
        auto win = CCDirector::get()->getWinSize();
        label = CCLabelBMFont::create("", "chatFont.fnt");
        label->setScale(0.55f);
        label->setPosition({win.width / 2.f, win.height - 14.f});
        this->addChild(label);
        this->scheduleUpdate();
        return true;
    }

    void update(float dt) override {
        g.meter.onFrame(dt);
        t -= dt;
        if (t > 0.f) return;
        t = 0.15f;
        std::string s;
        ccColor3B col = ccc3(255, 255, 255);
        if (g.mode == BotMode::Record) {
            s = "REC  step " + std::to_string(g.step) + "  clicks " + std::to_string(g.rec.m.inputs.size());
            col = ccc3(255, 80, 80);
        } else if (g.mode == BotMode::Replay) {
            s = "PLAY  step " + std::to_string(g.step) + " / " + std::to_string(g.play.frames);
            col = ccc3(90, 255, 120);
            if (g.desynced) {
                char buf[64];
                std::snprintf(buf, sizeof(buf), "  DESYNC at %d (%.0f px)", g.desyncStep, g.desyncDist);
                s += buf;
                col = ccc3(255, 190, 60);
            }
        } else {
            s = "step " + std::to_string(g.step);
        }
        s += "   TPS " + std::to_string(g.meter.tps) + "  FPS " + std::to_string(g.meter.fps);
        label->setString(s.c_str());
        label->setColor(col);
    }
};

class $modify(FBBaseLayer, GJBaseGameLayer) {
    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        auto pl = typeinfo_cast<PlayLayer*>(this);
        if (pl && Mod::get()->getSettingValue<bool>("enabled") && countTick(isHalfTick, isLastTick)) {
            g.step++;
            g.meter.onStep();
            int interval = static_cast<int>(Mod::get()->getSettingValue<int64_t>("check-interval"));

            if (g.mode == BotMode::Record) {
                if (interval > 0 && g.step % interval == 0 && m_player1) {
                    g.rec.check(g.step, m_player1->getPositionX(), m_player1->getPositionY());
                }
            } else if (g.mode == BotMode::Replay) {
                std::vector<fb::Input> ins;
                fb::inputsAt(g.play, g.cursor, g.step, ins);
                g.injecting = true;
                for (auto const& in : ins) {
                    GJBaseGameLayer::handleButton(in.down, in.button, !in.p2);
                }
                g.injecting = false;

                if (m_player1) {
                    float tol = static_cast<float>(Mod::get()->getSettingValue<double>("desync-tolerance"));
                    auto r = fb::checkAt(g.play, g.cursor, g.step, m_player1->getPositionX(),
                                         m_player1->getPositionY(), tol);
                    if (r.bad && !g.desynced) {
                        g.desynced = true;
                        g.desyncStep = g.step;
                        g.desyncDist = r.dist;
                    }
                }
                if (g.step > g.play.frames + 2 && Mod::get()->getSettingValue<bool>("stop-at-end")) {
                    g.mode = BotMode::Idle;
                    Notification::create("Replay finished", NotificationIcon::Info)->show();
                }
            }
        }
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
    }

    void handleButton(bool down, int button, bool isPlayer1) {
        auto pl = typeinfo_cast<PlayLayer*>(this);
        if (pl && Mod::get()->getSettingValue<bool>("enabled")) {
            if (g.mode == BotMode::Replay && !g.injecting) return;  // ignore real input
            if (g.mode == BotMode::Record && !g.injecting) {
                g.rec.input(g.step, down, button, !isPlayer1);
            }
        }
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
    }
};

class $modify(FBPlayLayer, PlayLayer) {
    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();
        if (!Mod::get()->getSettingValue<bool>("enabled")) return;
        g.replayUsed = false;
        g.step = 0;
        g.levelName = m_level ? std::string(m_level->m_levelName.c_str()) : std::string();
        refreshFiles();
        if (Mod::get()->getSettingValue<bool>("show-hud")) {
            if (auto hud = BotHud::create()) m_uiLayer->addChild(hud, 60);
        }
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        if (!Mod::get()->getSettingValue<bool>("enabled")) return;
        g.step = 0;
        if (g.mode == BotMode::Record) {
            g.rec = fb::Recorder{};
            g.rec.m.level = g.levelName;
            g.rec.m.tps = g.meter.tps > 0 ? g.meter.tps : 240;
        } else if (g.mode == BotMode::Replay) {
            g.cursor = fb::Cursor{};
            g.desynced = false;
            g.replayUsed = true;
        }
    }

    void destroyPlayer(PlayerObject* player, GameObject* obj) {
        bool wasDead = m_player1 && m_player1->m_isDead;
        PlayLayer::destroyPlayer(player, obj);
        if (g.mode == BotMode::Record && !wasDead && m_player1 && m_player1->m_isDead) {
            float pct = this->getCurrentPercent();
            if (pct >= g.bestPct) {
                g.bestPct = pct;
                g.best = g.rec.m;
                g.best.frames = g.step;
            }
        }
    }

    void levelComplete() {
        PlayLayer::levelComplete();
        if (g.mode == BotMode::Record) {
            g.rec.m.frames = g.step;
            g.best = g.rec.m;
            g.bestPct = 100.f;
            if (Mod::get()->getSettingValue<bool>("autosave-complete")) {
                finishRecording(true);
                g.mode = BotMode::Idle;
                g.best = fb::Macro{};
            }
        }
    }

    void onQuit() {
        if (g.mode == BotMode::Record) finishRecording(false);
        g.mode = BotMode::Idle;
        g.best = fb::Macro{};
        g.bestPct = -1.f;
        PlayLayer::onQuit();
    }
};

class $modify(FBGameLevel, GJGameLevel) {
    void savePercentage(int percent, bool isPracticeMode, int clicks, int attempts, bool isChkValid) {
        if (g.replayUsed && Mod::get()->getSettingValue<bool>("safe-mode")) return;
        GJGameLevel::savePercentage(percent, isPracticeMode, clicks, attempts, isChkValid);
    }
};

class $modify(FBPauseLayer, PauseLayer) {
    struct Fields {
        ButtonSprite* macroSpr = nullptr;
    };

    void customSetup() {
        PauseLayer::customSetup();
        if (!Mod::get()->getSettingValue<bool>("enabled")) return;
        refreshFiles();

        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        auto win = CCDirector::get()->getWinSize();
        float x = 70.f;
        float y = win.height / 2.f + 60.f;

        auto add = [&](std::string const& text, SEL_MenuHandler sel, ButtonSprite** out) {
            auto spr = ButtonSprite::create(text.c_str());
            spr->setScale(0.6f);
            auto btn = CCMenuItemSpriteExtra::create(spr, this, sel);
            btn->setPosition({x, y});
            menu->addChild(btn);
            y -= 32.f;
            if (out) *out = spr;
        };
        add("Record", menu_selector(FBPauseLayer::onRecord), nullptr);
        add("Replay", menu_selector(FBPauseLayer::onReplay), nullptr);
        add("Stop", menu_selector(FBPauseLayer::onStop), nullptr);
        add("Macro: " + shortName(), menu_selector(FBPauseLayer::onCycle), &m_fields->macroSpr);
        add("Stats", menu_selector(FBPauseLayer::onStats), nullptr);
        this->addChild(menu, 50);
    }

    static std::string shortName() {
        std::string n = selectedName();
        if (n.size() > 18) n = n.substr(0, 15) + "...";
        return n;
    }

    void onRecord(CCObject*) {
        g.mode = BotMode::Record;
        g.best = fb::Macro{};
        g.bestPct = -1.f;
        Notification::create("Recording. Play, stop when you want.", NotificationIcon::Info)->show();
        this->onRestart(nullptr);
    }

    void onReplay(CCObject*) {
        if (g.files.empty() || !loadMacro(selectedName(), g.play)) {
            Notification::create("No macro to replay", NotificationIcon::Warning)->show();
            return;
        }
        if (!g.play.level.empty() && g.play.level != g.levelName) {
            Notification::create("Macro was recorded on: " + g.play.level, NotificationIcon::Warning)->show();
        }
        if (g.meter.tps > 0 && g.play.tps != g.meter.tps) {
            Notification::create("TPS differs: macro " + std::to_string(g.play.tps) + ", game " +
                                 std::to_string(g.meter.tps), NotificationIcon::Warning)->show();
        }
        g.mode = BotMode::Replay;
        this->onRestart(nullptr);
    }

    void onStop(CCObject*) {
        if (g.mode == BotMode::Record) finishRecording(true);
        g.mode = BotMode::Idle;
        g.best = fb::Macro{};
        g.bestPct = -1.f;
        Notification::create("Stopped", NotificationIcon::Info)->show();
    }

    void onCycle(CCObject*) {
        refreshFiles();
        if (g.files.empty()) {
            Notification::create("No macros saved yet", NotificationIcon::Warning)->show();
            return;
        }
        g.fileIndex = (g.fileIndex + 1) % static_cast<int>(g.files.size());
        if (m_fields->macroSpr) m_fields->macroSpr->setString(("Macro: " + shortName()).c_str());
    }

    void onStats(CCObject*) {
        fb::Macro m;
        if (g.files.empty() || !loadMacro(selectedName(), m)) {
            Notification::create("No macro selected", NotificationIcon::Warning)->show();
            return;
        }
        FLAlertLayer::create("Macro stats", fb::statsText(m, selectedName()), "OK")->show();
    }
};
