#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <random>

using namespace geode::prelude;

namespace {
    constexpr int ID_BLOCK = 1;
    constexpr int ID_SPIKE = 8;
    constexpr float GROUND_Y = 105.f; // центр первой строки блоков

    struct Diff {
        float gapMin, gapMax;
        int wSingle, wDouble, wTriple, wBlock;
    };

    Diff getDiff(std::string const& name) {
        if (name == "Easy")   return {330.f, 420.f, 70, 30, 0, 0};
        if (name == "Hard")   return {210.f, 300.f, 25, 30, 25, 20};
        if (name == "Insane") return {180.f, 240.f, 15, 25, 30, 30};
        return {270.f, 360.f, 40, 40, 10, 10}; // Normal
    }
}

class $modify(ALBEditorUI, EditorUI) {
    bool init(LevelEditorLayer* layer) {
        if (!EditorUI::init(layer)) return false;

        auto winSize = CCDirector::get()->getWinSize();
        auto spr = ButtonSprite::create("Build");
        auto btn = CCMenuItemSpriteExtra::create(
            spr, this, menu_selector(ALBEditorUI::onAutoBuild)
        );
        auto menu = CCMenu::create();
        menu->addChild(btn);
        menu->setPosition({winSize.width - 60.f, winSize.height - 30.f});
        this->addChild(menu, 100);
        return true;
    }

    void onAutoBuild(CCObject*) {
        auto lel = m_editorLayer;
        if (!lel) return;

        auto mod = Mod::get();
        auto diff = getDiff(mod->getSettingValue<std::string>("difficulty"));
        int count = static_cast<int>(mod->getSettingValue<int64_t>("length"));
        auto seedSetting = mod->getSettingValue<int64_t>("seed");

        std::mt19937 rng(seedSetting != 0
            ? static_cast<unsigned>(seedSetting)
            : std::random_device{}());

        // начинаем после последнего объекта на уровне
        float x = 300.f;
        if (lel->m_objects) {
            for (auto* obj : CCArrayExt<GameObject*>(lel->m_objects)) {
                x = std::max(x, obj->getPositionX() + 300.f);
            }
        }

        std::uniform_real_distribution<float> gapDist(diff.gapMin, diff.gapMax);
        int totalW = diff.wSingle + diff.wDouble + diff.wTriple + diff.wBlock;
        std::uniform_int_distribution<int> pick(0, totalW - 1);

        int placed = 0;
        for (int i = 0; i < count; i++) {
            int r = pick(rng);
            float width = 30.f;

            if (r < diff.wSingle) {
                lel->createObject(ID_SPIKE, {x, GROUND_Y}, false);
                placed += 1;
            } else if (r < diff.wSingle + diff.wDouble) {
                lel->createObject(ID_SPIKE, {x, GROUND_Y}, false);
                lel->createObject(ID_SPIKE, {x + 30.f, GROUND_Y}, false);
                width = 60.f;
                placed += 2;
            } else if (r < diff.wSingle + diff.wDouble + diff.wTriple) {
                for (int k = 0; k < 3; k++) {
                    lel->createObject(ID_SPIKE, {x + 30.f * k, GROUND_Y}, false);
                }
                width = 90.f;
                placed += 3;
            } else {
                lel->createObject(ID_BLOCK, {x, GROUND_Y}, false);
                lel->createObject(ID_SPIKE, {x + 30.f, GROUND_Y}, false);
                width = 60.f;
                placed += 2;
            }
            x += width + gapDist(rng);
        }

        Notification::create(
            fmt::format("Built {} objects", placed),
            NotificationIcon::Success
        )->show();
    }
};
