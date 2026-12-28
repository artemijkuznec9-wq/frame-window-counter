#include <Geode/Geode.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>

using namespace geode::prelude;

class $modify(BuffEditorLayer, LevelEditorLayer) {
    struct Fields {
        std::vector<CCPoint> path;
    };

    void onPlaytest() {
        LevelEditorLayer::onPlaytest();
        m_fields->path.clear();
    }

    void postUpdate(float dt) {
        LevelEditorLayer::postUpdate(dt);
        if (m_playbackMode != PlaybackMode::Playing) return;
        if (!m_player1 || m_player1->m_isDead) return;
        m_fields->path.push_back(m_player1->getPosition());
    }

    int placeSpikes() {
        auto& path = m_fields->path;
        if (path.empty()) return 0;

        float gap = 10.f;   // запас: меньше = сложнее
        int count = 0;

        for (float x = path.front().x + 60.f; x < path.back().x; x += 30.f) {
            float low = 100000.f, high = -100000.f;
            for (auto const& p : path) {
                if (std::abs(p.x - x) > 30.f) continue;
                low = std::min(low, p.y);
                high = std::max(high, p.y);
            }
            if (high < low) continue;

            float down = low - 30.f - gap;
            if (down >= 105.f) {
                this->createObject(8, {x, down}, false);
                count++;
            }

            if (auto top = this->createObject(8, {x, high + 30.f + gap}, false)) {
                top->setRotation(180.f);
                count++;
            }
        }
        return count;
    }
};

class $modify(BuffPauseLayer, EditorPauseLayer) {
    bool init(LevelEditorLayer* editor) {
        if (!EditorPauseLayer::init(editor)) return false;

        auto size = CCDirector::sharedDirector()->getWinSize();
        auto menu = CCMenu::create();
        menu->setPosition({size.width / 2, size.height - 25.f});

        auto button = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Spikes"), this,
            menu_selector(BuffPauseLayer::onSpikes)
        );
        menu->addChild(button);
        this->addChild(menu, 100);
        return true;
    }

    void onSpikes(CCObject*) {
        int count = static_cast<BuffEditorLayer*>(m_editorLayer)->placeSpikes();
        auto text = fmt::format("Spikes: {}", count);
        Notification::create(text.c_str())->show();
    }
};
