#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

using namespace geode::prelude;

// Состояние текущей попытки (в игре одновременно активен один PlayLayer)
namespace {
    int g_step = 0;          // номер текущего физического шага (кадра) в попытке
    int g_lastJumpStep = -1; // кадр предыдущего клика
    int g_jumpCount = 0;     // сколько кликов в этой попытке
    CCLabelBMFont* g_label = nullptr;

    void updateLabel(std::string const& text) {
        if (g_label) g_label->setString(text.c_str());
    }

    void resetState() {
        g_step = 0;
        g_lastJumpStep = -1;
        g_jumpCount = 0;
        updateLabel("Frame: 0");
    }
}

class $modify(FWCBaseLayer, GJBaseGameLayer) {
    // Вызывается на каждый физический шаг (учитывает TPS-байпас).
    // В GD 2.2081 у функции три аргумента; полушаги (isHalfTick) не считаем.
    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        if (!isHalfTick && typeinfo_cast<PlayLayer*>(this)) {
            g_step++;
        }
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
    }

    // Вызывается, когда игра обрабатывает нажатие/отпускание кнопки
    void handleButton(bool down, int button, bool isPlayer1) {
        GJBaseGameLayer::handleButton(down, button, isPlayer1);

        if (!down || button != 1) return; // 1 = кнопка прыжка
        if (!typeinfo_cast<PlayLayer*>(this)) return;
        if (!Mod::get()->getSettingValue<bool>("show-label")) return;

        g_jumpCount++;
        int delta = g_lastJumpStep < 0 ? 0 : g_step - g_lastJumpStep;
        g_lastJumpStep = g_step;

        auto text = fmt::format("Jump #{}: frame {} (+{})", g_jumpCount, g_step, delta);
        updateLabel(text);

        if (Mod::get()->getSettingValue<bool>("log-to-console")) {
            log::info("{}", text);
        }
    }
};

class $modify(FWCPlayLayer, PlayLayer) {
    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();

        auto winSize = CCDirector::get()->getWinSize();
        auto label = CCLabelBMFont::create("Frame: 0", "bigFont.fnt");
        label->setScale(0.4f);
        label->setAnchorPoint({0.f, 1.f});
        label->setPosition({8.f, winSize.height - 8.f});
        label->setOpacity(200);
        label->setZOrder(100);
        m_uiLayer->addChild(label);

        g_label = label;
        resetState();
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        resetState();
    }

    void onQuit() {
        g_label = nullptr;
        PlayLayer::onQuit();
    }
};
