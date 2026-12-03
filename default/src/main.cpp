#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <algorithm>
#include <cmath>
#include <map>
#include <random>
#include <string>
#include <vector>

using namespace geode::prelude;

// ---- LOGIC BEGIN ----------------------------------------------------------
namespace fsc {

struct RGB { int r, g, b; };

struct Msg {
    std::string name;
    RGB color;
    std::string text;
    bool highlight = false;
};

struct Planned {
    float delay;
    Msg msg;
};

enum class Cat {
    Idle, DeathEarly, DeathMid, DeathHigh, DeathAlmost, SameSpot,
    Streak, Milestone, NewBest, Complete, DonateMsg
};

struct Pool {
    std::vector<std::string> en, ru;
};

inline Pool const& poolFor(Cat c) {
    static const Pool idle = {
        {"first", "hi chat", "gl", "this music is so good", "LUL", "Kappa",
         "is this the hardest level?", "how many attempts is this", "you got this",
         "bro is locked in", "chat is this real", "any tips?", "PogChamp", "lets go",
         "wait what level is this", "W stream", "imagine missing that", "noclip when",
         "streamer is cracked", "who is here from youtube", "my cat watches this", "i was here"},
        {"первый", "всем привет в чате", "удачи", "эта музыка огонь", "ЛОЛ",
         "это самый сложный уровень?", "сколько попыток уже", "ты сможешь", "бро в ударе",
         "чат это реально?", "есть советы?", "летс гоу", "что за уровень", "лучший стример",
         "я тут давно", "моя кошка смотрит"}};
    static const Pool early = {
        {"LUL", "that was fast", "warmup attempt", "skill issue", "bro just started", "oof",
         "0 to dead real quick"},
        {"ЛОЛ", "это было быстро", "разминочная попытка", "скилл ишью", "бро только начал", "оф",
         "0 до смерти за секунду"}};
    static const Pool mid = {
        {"F", "oof", "unlucky", "you got this", "rip", "that part is evil", "{pct}% not bad",
         "next one"},
        {"F", "оф", "не повезло", "ты сможешь", "рип", "эта часть злая", "{pct}% неплохо",
         "в следующий раз"}};
    static const Pool high = {
        {"NOOOOO", "SO CLOSE", "bro why", "my heart", "{pct}% PAIN", "no no no no", "CHOKE",
         "not like this"},
        {"НЕЕЕЕЕТ", "ТАК БЛИЗКО", "бро почему", "моё сердце", "{pct}% БОЛЬ", "ну нет", "ЧОК",
         "не так"}};
    static const Pool almost = {
        {"I CANT WATCH", "ACTUALLY INSANE", "{pct}%???", "NOT LIKE THIS", "RIP",
         "DELETE THE GAME", "i am crying", "so close it hurts"},
        {"Я НЕ МОГУ СМОТРЕТЬ", "ЭТО БЕЗУМИЕ", "{pct}%???", "НЕ ТАК", "РИП", "УДАЛИ ИГРУ",
         "я плачу", "ТАК БЛИЗКО ЧТО БОЛЬНО"}};
    static const Pool same = {
        {"same spot AGAIN", "this part is cursed", "skill issue fr", "maybe try jumping",
         "lmao same place", "you died here before"},
        {"опять то же место", "эта часть проклята", "скилл ишью", "попробуй прыгнуть",
         "лол снова тут", "тут ты уже умирал"}};
    static const Pool streak = {
        {"{n} deaths lol", "touch grass", "take a break", "{n} attempts and counting",
         "chat start a petition", "hydrate"},
        {"{n} смертей лол", "иди траву потрогай", "сделай перерыв", "{n} попыток и считаем",
         "чат давайте петицию", "попей воды"}};
    static const Pool mile = {
        {"LETS GOOOO", "halfway there", "dont choke", "{pct}% POG", "shaking",
         "this is the run", "dont die dont die", "CLUTCH", "heart rate rising"},
        {"ЛЕТС ГОУ", "половина пути", "не ломайся", "{pct}% ПОГ", "трясёт", "это тот самый ран",
         "не умирай не умирай", "КЛАТЧ", "пульс растёт"}};
    static const Pool best = {
        {"NEW BEST!!!", "PB PB PB", "POG", "lets gooo {pct}%", "new record!", "progress!!"},
        {"НОВЫЙ РЕКОРД!!!", "ПБ ПБ ПБ", "ПОГ", "летс гоу {pct}%", "новый рекорд!", "прогресс!!"}};
    static const Pool done = {
        {"GGGGG", "CLIP IT", "EZ", "legend", "W STREAMER", "LEVEL COMPLETE!!!", "NO WAY",
         "i knew you could", "clip it clip it", "POGGERS"},
        {"ГГГГГ", "КЛИП ЭТО", "ИЗИ", "легенда", "W СТРИМЕР", "УРОВЕНЬ ПРОЙДЕН!!!", "НЕ МОЖЕТ БЫТЬ",
         "я знал что сможешь", "клип клип клип", "ПОГГЕРС"}};
    static const Pool donate = {
        {"keep going!", "you got this", "buy yourself a cube skin", "for the next attempt",
         "love the stream", "dont give up", "RNG blessing", "gg"},
        {"давай дальше!", "ты сможешь", "купи себе скин", "на следующую попытку", "люблю стрим",
         "не сдавайся", "рнг в помощь", "gg"}};
    switch (c) {
        case Cat::DeathEarly: return early;
        case Cat::DeathMid: return mid;
        case Cat::DeathHigh: return high;
        case Cat::DeathAlmost: return almost;
        case Cat::SameSpot: return same;
        case Cat::Streak: return streak;
        case Cat::Milestone: return mile;
        case Cat::NewBest: return best;
        case Cat::Complete: return done;
        case Cat::DonateMsg: return donate;
        default: return idle;
    }
}

static const std::vector<std::string> NAMES = {
    "xX_DashLord_Xx", "SpikeEnjoyer", "cubeEnthusiast", "NoClipNick", "demon_slayer_07",
    "frame_perfect", "orb_hunter", "GeodeFan", "RobTopFan", "wave_main", "ShipSimp",
    "ufo_andy", "robo_bob", "spiderSam", "lag_victim", "ZeroPercent", "jump_scare",
    "TripleSpike", "clutch_king", "SilentEnjoyer", "Nine_Circles", "StereoMadness",
    "gd_grandma", "coin_collector", "pad_dancer", "CBF_user", "practice_mode",
    "portal_hopper", "mirror_man", "PercentPete", "attempt_9999", "blue_orb_bob",
    "dashorb_dan", "slope_sally", "tiny_wave", "Extreme_Ed", "LevelVerifier", "Rate_Pls",
    "StarGrinder", "moon_collector"};

static const RGB COLORS[] = {
    {255, 99, 71},  {100, 149, 237}, {30, 200, 70},  {220, 80, 80},   {255, 127, 80},
    {154, 205, 50}, {255, 69, 150},  {80, 200, 140}, {218, 165, 32},  {210, 105, 30},
    {95, 158, 160}, {255, 105, 180}, {170, 100, 255}, {0, 200, 255}};
constexpr int COLOR_COUNT = 14;

struct State {
    std::mt19937 rng{1};
    int deaths = 0;
    float lastDeathPct = -100.f;
    std::map<std::string, float> best;
};

inline int rndInt(std::mt19937& rng, int a, int b) {
    return std::uniform_int_distribution<int>(a, b)(rng);
}
inline float rndF(std::mt19937& rng, float a, float b) {
    return std::uniform_real_distribution<float>(a, b)(rng);
}

inline std::string replaceAll(std::string s, std::string const& from, std::string const& to) {
    size_t pos = 0;
    while ((pos = s.find(from, pos)) != std::string::npos) {
        s.replace(pos, from.size(), to);
        pos += to.size();
    }
    return s;
}

inline std::string pickText(Cat c, std::string const& lang, int pct, int n,
                            std::mt19937& rng, std::vector<std::string> const& custom) {
    if (c == Cat::Idle && !custom.empty() && rndInt(rng, 0, 99) < 35) {
        return custom[rndInt(rng, 0, static_cast<int>(custom.size()) - 1)];
    }
    auto const& pool = poolFor(c);
    bool ru = lang == "Русский" || (lang == "Mixed" && rndInt(rng, 0, 1) == 1);
    auto const& list = ru ? pool.ru : pool.en;
    std::string s = list[rndInt(rng, 0, static_cast<int>(list.size()) - 1)];
    s = replaceAll(s, "{pct}", std::to_string(pct));
    s = replaceAll(s, "{n}", std::to_string(n));
    return s;
}

inline Msg makeMsg(Cat c, std::string const& lang, int pct, int n, std::mt19937& rng,
                   std::vector<std::string> const& custom) {
    Msg m;
    m.name = NAMES[rndInt(rng, 0, static_cast<int>(NAMES.size()) - 1)];
    m.color = COLORS[rndInt(rng, 0, COLOR_COUNT - 1)];
    m.text = pickText(c, lang, pct, n, rng, custom);
    return m;
}

inline Msg makeDonation(std::string const& lang, std::mt19937& rng) {
    static const int amounts[] = {1, 2, 5, 5, 10, 20, 50, 100};
    Msg m;
    m.name = NAMES[rndInt(rng, 0, static_cast<int>(NAMES.size()) - 1)];
    m.color = {255, 215, 0};
    int amt = amounts[rndInt(rng, 0, 7)];
    std::string t = pickText(Cat::DonateMsg, lang, 0, 0, rng, {});
    m.text = "donated $" + std::to_string(amt) + ": " + t;
    m.highlight = true;
    return m;
}

inline Msg makeUnique(Cat c, std::string const& lang, int pct, int n, std::mt19937& rng,
                      std::vector<std::string> const& custom,
                      std::vector<Planned> const& soFar) {
    Msg m;
    for (int tries = 0; tries < 6; ++tries) {
        m = makeMsg(c, lang, pct, n, rng, custom);
        bool dup = false;
        for (auto const& p : soFar) {
            if (p.msg.text == m.text) dup = true;
        }
        if (!dup) break;
    }
    return m;
}

inline std::vector<Planned> planDeath(State& st, std::string const& level, float pct,
                                      std::string const& lang,
                                      std::vector<std::string> const& custom) {
    st.deaths++;
    bool same = st.deaths > 1 && std::fabs(pct - st.lastDeathPct) <= 2.f;
    st.lastDeathPct = pct;
    float& best = st.best[level];
    bool newBest = pct >= 3.f && pct > best + 0.5f;
    if (newBest) best = pct;

    std::vector<Cat> cats;
    if (newBest) cats.push_back(Cat::NewBest);
    if (same) cats.push_back(Cat::SameSpot);
    int d = st.deaths;
    if (d == 10 || d == 25 || d == 50 || d == 100 || d == 200) cats.push_back(Cat::Streak);

    Cat base = pct < 30.f ? Cat::DeathEarly
             : pct < 75.f ? Cat::DeathMid
             : pct < 95.f ? Cat::DeathHigh
                          : Cat::DeathAlmost;
    int count = pct < 30.f ? 1 + rndInt(st.rng, 0, 1)
              : pct < 75.f ? 2 + rndInt(st.rng, 0, 1)
              : pct < 95.f ? 3 + rndInt(st.rng, 0, 2)
                           : 4 + rndInt(st.rng, 0, 2);
    count = std::max(count, static_cast<int>(cats.size()));

    std::vector<Planned> out;
    float t = rndF(st.rng, 0.15f, 0.5f);
    for (int i = 0; i < count; ++i) {
        Cat c = i < static_cast<int>(cats.size()) ? cats[i] : base;
        out.push_back({t, makeUnique(c, lang, static_cast<int>(pct), d, st.rng, custom, out)});
        t += rndF(st.rng, 0.2f, 0.7f);
    }
    return out;
}

inline std::vector<Planned> planMilestone(State& st, int milestone, std::string const& lang) {
    std::vector<Planned> out;
    int count = rndInt(st.rng, 2, 4);
    float t = rndF(st.rng, 0.1f, 0.4f);
    for (int i = 0; i < count; ++i) {
        out.push_back({t, makeUnique(Cat::Milestone, lang, milestone, st.deaths, st.rng, {}, out)});
        t += rndF(st.rng, 0.15f, 0.5f);
    }
    return out;
}

inline std::vector<Planned> planComplete(State& st, std::string const& lang, bool donations) {
    std::vector<Planned> out;
    int count = rndInt(st.rng, 6, 10);
    float t = rndF(st.rng, 0.1f, 0.4f);
    for (int i = 0; i < count; ++i) {
        out.push_back({t, makeUnique(Cat::Complete, lang, 100, st.deaths, st.rng, {}, out)});
        t += rndF(st.rng, 0.1f, 0.45f);
    }
    if (donations && rndInt(st.rng, 0, 99) < 70) {
        out.push_back({t + 0.3f, makeDonation(lang, st.rng)});
    }
    return out;
}

inline float idleInterval(std::string const& chatter, std::mt19937& rng) {
    if (chatter == "Rare") return rndF(rng, 9.f, 16.f);
    if (chatter == "Spam") return rndF(rng, 1.f, 2.5f);
    if (chatter == "Off") return -1.f;
    return rndF(rng, 4.f, 9.f);
}

inline int baseViewers(std::string const& size, std::mt19937& rng) {
    if (size == "Small") return rndInt(rng, 15, 90);
    if (size == "Huge") return rndInt(rng, 3000, 15000);
    return rndInt(rng, 250, 900);
}

inline std::string formatNumber(int v) {
    std::string s = std::to_string(v);
    for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(i, ",");
    return s;
}

inline std::vector<std::string> splitCustom(std::string const& s) {
    std::vector<std::string> out;
    std::string cur;
    for (char ch : s) {
        if (ch == '|') {
            if (!cur.empty()) out.push_back(cur);
            cur.clear();
        } else {
            cur += ch;
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

}  // namespace fsc
// ---- LOGIC END ------------------------------------------------------------

class ChatNode;
static ChatNode* g_chat = nullptr;

class ChatNode : public CCNode {
public:
    struct Cfg {
        bool right = false;
        std::string lang = "English";
        std::string chatter = "Normal";
        std::string viewersSize = "Medium";
        int maxLines = 7;
        float scale = 1.f;
        float opacity = 0.9f;
        float life = 12.f;
        bool bg = true;
        bool viewerCounter = true;
        bool rDeath = true, rMile = true, rComplete = true, donations = true;
        std::vector<std::string> custom;
    };

    struct Line {
        Ref<CCNodeRGBA> node;
        float age = 0.f;
        float y = 0.f;
        float life = 12.f;
    };

    Cfg cfg;
    fsc::State st;
    std::vector<Line> lines;
    std::vector<fsc::Planned> pending;
    CCLabelBMFont* liveLabel = nullptr;
    CCLabelBMFont* viewLabel = nullptr;
    float idleTimer = 3.f;
    float viewerTimer = 0.f;
    float viewers = 100.f;
    bool armed = false;
    bool completed = false;
    bool hit[6] = {false, false, false, false, false, false};

    static ChatNode* create() {
        auto ret = new ChatNode();
        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }

    ~ChatNode() override {
        if (g_chat == this) g_chat = nullptr;
    }

    void loadCfg() {
        auto mod = Mod::get();
        cfg.right = mod->getSettingValue<std::string>("position") == "Right";
        cfg.lang = mod->getSettingValue<std::string>("language");
        cfg.chatter = mod->getSettingValue<std::string>("chatter");
        cfg.viewersSize = mod->getSettingValue<std::string>("viewers");
        cfg.maxLines = static_cast<int>(mod->getSettingValue<int64_t>("lines"));
        cfg.scale = static_cast<float>(mod->getSettingValue<double>("scale"));
        cfg.opacity = static_cast<float>(mod->getSettingValue<int64_t>("opacity")) / 100.f;
        cfg.life = static_cast<float>(mod->getSettingValue<double>("life"));
        cfg.bg = mod->getSettingValue<bool>("background");
        cfg.viewerCounter = mod->getSettingValue<bool>("viewer-counter");
        cfg.rDeath = mod->getSettingValue<bool>("react-death");
        cfg.rMile = mod->getSettingValue<bool>("react-milestones");
        cfg.rComplete = mod->getSettingValue<bool>("react-complete");
        cfg.donations = mod->getSettingValue<bool>("donations");
        cfg.custom = fsc::splitCustom(mod->getSettingValue<std::string>("custom-lines"));
    }

    bool init() override {
        if (!CCNode::init()) return false;
        loadCfg();
        st.rng.seed(std::random_device{}());
        viewers = static_cast<float>(fsc::baseViewers(cfg.viewersSize, st.rng));

        auto winSize = CCDirector::get()->getWinSize();
        float offsetY = static_cast<float>(Mod::get()->getSettingValue<int64_t>("offset-y"));
        this->setPosition({cfg.right ? winSize.width - 8.f : 8.f, offsetY});

        float top = cfg.maxLines * 17.f * cfg.scale + 8.f * cfg.scale;
        liveLabel = CCLabelBMFont::create("LIVE", "bigFont.fnt");
        liveLabel->setScale(0.3f * cfg.scale);
        liveLabel->setColor(ccc3(255, 60, 60));
        liveLabel->setAnchorPoint({0.f, 0.5f});
        viewLabel = CCLabelBMFont::create("", "chatFont.fnt");
        viewLabel->setScale(0.5f * cfg.scale);
        viewLabel->setAnchorPoint({0.f, 0.5f});
        liveLabel->setPosition({cfg.right ? -110.f * cfg.scale : 0.f, top});
        viewLabel->setPosition({cfg.right ? -110.f * cfg.scale + 38.f * cfg.scale
                                          : 38.f * cfg.scale, top});
        liveLabel->setVisible(cfg.viewerCounter);
        viewLabel->setVisible(cfg.viewerCounter);
        this->addChild(liveLabel);
        this->addChild(viewLabel);
        refreshViewers();

        idleTimer = fsc::idleInterval(cfg.chatter, st.rng);
        this->scheduleUpdate();
        return true;
    }

    void refreshViewers() {
        if (viewLabel) {
            viewLabel->setString((fsc::formatNumber(static_cast<int>(viewers)) + " viewers").c_str());
        }
    }

    void enqueue(std::vector<fsc::Planned> const& plan) {
        for (auto const& p : plan) pending.push_back(p);
    }

    void pushMsg(fsc::Msg const& m) {
        float s = cfg.scale;
        auto node = CCNodeRGBA::create();
        node->setCascadeOpacityEnabled(true);

        auto name = CCLabelBMFont::create((m.name + ":").c_str(), "bigFont.fnt");
        name->setScale(0.26f * s);
        name->setAnchorPoint({0.f, 0.5f});
        name->setColor(ccc3(m.color.r, m.color.g, m.color.b));
        float nameW = name->getContentSize().width * name->getScale();

        auto text = CCLabelBMFont::create(m.text.c_str(), "chatFont.fnt");
        text->setScale(0.5f * s);
        text->setAnchorPoint({0.f, 0.5f});
        float textW = text->getContentSize().width * text->getScale();
        text->setPositionX(nameW + 5.f * s);
        float total = nameW + 5.f * s + textW;

        if (cfg.bg) {
            float h = 15.f * s;
            auto bg = CCLayerColor::create(
                m.highlight ? ccc4(110, 80, 0, 150) : ccc4(0, 0, 0, 110), total + 8.f * s, h);
            bg->setPosition({-4.f * s, -h / 2.f});
            node->addChild(bg, -1);
        }
        node->addChild(name);
        node->addChild(text);
        node->setPositionX(cfg.right ? -total : 0.f);
        node->setPositionY(-17.f * s);
        node->setOpacity(0);
        this->addChild(node);

        Line line;
        line.node = node;
        line.y = -17.f * s;
        line.life = cfg.life;
        lines.push_back(line);

        while (static_cast<int>(lines.size()) > cfg.maxLines) {
            lines.front().node->removeFromParent();
            lines.erase(lines.begin());
        }
    }

    void onAttemptStart() {
        loadCfg();
        armed = false;
        completed = false;
        for (auto& h : hit) h = false;
    }

    void onDeath(float pct, std::string const& level) {
        if (!cfg.rDeath) return;
        enqueue(fsc::planDeath(st, level, pct, cfg.lang, cfg.custom));
    }

    void onComplete() {
        if (completed) return;
        completed = true;
        if (!cfg.rComplete) return;
        viewers *= 1.4f;
        enqueue(fsc::planComplete(st, cfg.lang, cfg.donations));
    }

    void pollMilestones() {
        auto pl = PlayLayer::get();
        if (!pl || !pl->m_player1 || pl->m_player1->m_isDead) return;
        float pct = pl->getCurrentPercent();
        static const int M[6] = {25, 50, 75, 90, 95, 99};
        if (!armed) {
            for (int i = 0; i < 6; ++i) if (pct >= M[i]) hit[i] = true;
            armed = true;
            return;
        }
        if (!cfg.rMile) return;
        for (int i = 0; i < 6; ++i) {
            if (!hit[i] && pct >= M[i]) {
                hit[i] = true;
                enqueue(fsc::planMilestone(st, M[i], cfg.lang));
                viewers *= (M[i] >= 90 ? 1.12f : 1.03f);
            }
        }
    }

    void update(float dt) override {
        for (auto it = pending.begin(); it != pending.end();) {
            it->delay -= dt;
            if (it->delay <= 0.f) {
                pushMsg(it->msg);
                it = pending.erase(it);
            } else {
                ++it;
            }
        }

        if (cfg.chatter != "Off") {
            idleTimer -= dt;
            if (idleTimer <= 0.f) {
                pushMsg(fsc::makeMsg(fsc::Cat::Idle, cfg.lang, 0, st.deaths, st.rng, cfg.custom));
                idleTimer = fsc::idleInterval(cfg.chatter, st.rng);
            }
        }

        pollMilestones();

        viewerTimer -= dt;
        if (viewerTimer <= 0.f) {
            viewerTimer = 1.5f;
            viewers = std::max(5.f, viewers * fsc::rndF(st.rng, 0.985f, 1.02f));
            refreshViewers();
        }

        float lineH = 17.f * cfg.scale;
        int n = static_cast<int>(lines.size());
        for (int i = 0; i < n; ++i) {
            auto& L = lines[i];
            L.age += dt;
            float target = (n - 1 - i) * lineH;
            L.y += (target - L.y) * std::min(1.f, dt * 14.f);
            L.node->setPositionY(L.y);
            float a = 1.f;
            if (L.age < 0.2f) a = L.age / 0.2f;
            float left = L.life - L.age;
            if (left < 0.6f) a = std::min(a, std::max(0.f, left / 0.6f));
            L.node->setOpacity(static_cast<unsigned char>(255.f * a * cfg.opacity));
        }
        for (size_t i = 0; i < lines.size();) {
            if (lines[i].age >= lines[i].life) {
                lines[i].node->removeFromParent();
                lines.erase(lines.begin() + i);
            } else {
                ++i;
            }
        }
    }
};

class $modify(FSCPlayLayer, PlayLayer) {
    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();
        if (!Mod::get()->getSettingValue<bool>("enabled")) return;
        auto chat = ChatNode::create();
        if (!chat) return;
        m_uiLayer->addChild(chat, 50);
        g_chat = chat;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        if (g_chat) g_chat->onAttemptStart();
    }

    void destroyPlayer(PlayerObject* player, GameObject* obj) {
        bool wasDead = m_player1 && m_player1->m_isDead;
        PlayLayer::destroyPlayer(player, obj);
        if (g_chat && !wasDead && m_player1 && m_player1->m_isDead) {
            std::string level = m_level ? std::string(m_level->m_levelName.c_str()) : std::string();
            g_chat->onDeath(this->getCurrentPercent(), level);
        }
    }

    void levelComplete() {
        PlayLayer::levelComplete();
        if (g_chat) g_chat->onComplete();
    }
};
