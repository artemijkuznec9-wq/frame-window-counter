#include <Geode/Geode.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>

using namespace geode::prelude;

class $modify(BuffEditorLayer, LevelEditorLayer) {
    struct Fields {
        std::vector<CCPoint> path;
        CCDrawNode* line = nullptr;
    };

    void onPlaytest() {
        LevelEditorLayer::onPlaytest();
        m_fields->path.clear();

        if (!m_fields->line) {
            auto line = CCDrawNode::create();
            m_objectLayer->addChild(line, 10000);
            m_fields->line = line;
        }
        m_fields->line->clear();

        Notification::create("Macro Buff: запись пошла")->show();
    }

    void postUpdate(float dt) {
        LevelEditorLayer::postUpdate(dt);

        if (m_playbackMode != PlaybackMode::Playing) return;
        if (!m_player1 || !m_fields->line) return;

        CCPoint pos = m_player1->getPosition();
        auto& path = m_fields->path;

        if (!path.empty()) {
            m_fields->line->drawSegment(path.back(), pos, 1.5f, {0.f, 1.f, 0.f, 1.f});
        }
        path.push_back(pos);
    }

    void onStopPlaytest() {
        LevelEditorLayer::onStopPlaytest();
        auto text = fmt::format("Точек записано: {}", m_fields->path.size());
        Notification::create(text.c_str())->show();
    }
};
