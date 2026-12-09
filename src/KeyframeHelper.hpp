#pragma once
#include <Geode/Geode.hpp>
#include <vector>

using namespace geode::prelude;

struct RecordedKeyframe {
    CCPoint pos;
    float rotation;
    float scaleX;
    float scaleY;
    float duration;
};

// Плавающая мини-панель для визуальной записи Keyframe-триггеров (2.2)
class KeyframeHelperPanel : public CCLayer {
protected:
    std::vector<RecordedKeyframe> m_frames;
    float m_stepDuration = 0.5f;
    CCLabelBMFont* m_statusLbl = nullptr;
    CCLabelBMFont* m_durLbl = nullptr;

    GameObject* getPrimarySelected() {
        auto ui = EditorUI::get();
        if (!ui) return nullptr;
        if (ui->m_selectedObject) return ui->m_selectedObject;
        if (ui->m_selectedObjects && ui->m_selectedObjects->count() > 0) {
            return static_cast<GameObject*>(ui->m_selectedObjects->objectAtIndex(0));
        }
        return nullptr;
    }

    void updateLabels() {
        if (m_statusLbl) {
            m_statusLbl->setString(fmt::format("Frames: {}", m_frames.size()).c_str());
        }
        if (m_durLbl) {
            m_durLbl->setString(fmt::format("{:.2f}s", m_stepDuration).c_str());
        }
    }

    bool init() override {
        if (!CCLayer::init()) return false;
        this->setID("keyframe-helper-panel"_spr);

        auto winSize = CCDirector::sharedDirector()->getWinSize();

        auto bg = CCScale9Sprite::create("square02b_001.png");
        bg->setColor({15, 18, 28});
        bg->setOpacity(215);
        bg->setContentSize({270.f, 56.f});
        bg->setPosition({winSize.width / 2.f, winSize.height - 58.f});
        this->addChild(bg);

        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        this->addChild(menu, 5);

        float cx = winSize.width / 2.f;
        float cy = winSize.height - 58.f;

        m_statusLbl = CCLabelBMFont::create("Frames: 0", "goldFont.fnt");
        m_statusLbl->setScale(0.45f);
        m_statusLbl->setPosition({cx - 95.f, cy + 13.f});
        this->addChild(m_statusLbl, 5);

        m_durLbl = CCLabelBMFont::create("0.50s", "bigFont.fnt");
        m_durLbl->setScale(0.35f);
        m_durLbl->setPosition({cx - 95.f, cy - 11.f});
        this->addChild(m_durLbl, 5);

        auto minusSpr = ButtonSprite::create("-", "goldFont.fnt", "GJ_button_04.png", 0.7f);
        minusSpr->setScale(0.45f);
        auto minusBtn = CCMenuItemSpriteExtra::create(minusSpr, this, menu_selector(KeyframeHelperPanel::onDurMinus));
        minusBtn->setPosition({cx - 125.f, cy - 11.f});
        menu->addChild(minusBtn);

        auto plusSpr = ButtonSprite::create("+", "goldFont.fnt", "GJ_button_04.png", 0.7f);
        plusSpr->setScale(0.45f);
        auto plusBtn = CCMenuItemSpriteExtra::create(plusSpr, this, menu_selector(KeyframeHelperPanel::onDurPlus));
        plusBtn->setPosition({cx - 65.f, cy - 11.f});
        menu->addChild(plusBtn);

        auto recSpr = ButtonSprite::create("+ Frame", "goldFont.fnt", "GJ_button_01.png", 0.8f);
        recSpr->setScale(0.55f);
        auto recBtn = CCMenuItemSpriteExtra::create(recSpr, this, menu_selector(KeyframeHelperPanel::onRecordFrame));
        recBtn->setPosition({cx - 10.f, cy});
        menu->addChild(recBtn);

        auto bakeSpr = ButtonSprite::create("Bake", "goldFont.fnt", "GJ_button_05.png", 0.8f);
        bakeSpr->setScale(0.55f);
        auto bakeBtn = CCMenuItemSpriteExtra::create(bakeSpr, this, menu_selector(KeyframeHelperPanel::onBake));
        bakeBtn->setPosition({cx + 60.f, cy});
        menu->addChild(bakeBtn);

        auto closeSpr = CCSprite::createWithSpriteFrameName("GJ_closeBtn_001.png");
        closeSpr->setScale(0.55f);
        auto closeBtn = CCMenuItemSpriteExtra::create(closeSpr, this, menu_selector(KeyframeHelperPanel::onClose));
        closeBtn->setPosition({cx + 122.f, cy + 16.f});
        menu->addChild(closeBtn);

        return true;
    }

    void onDurMinus(CCObject*) {
        m_stepDuration = std::max(0.05f, m_stepDuration - 0.1f);
        updateLabels();
    }

    void onDurPlus(CCObject*) {
        m_stepDuration = std::min(5.0f, m_stepDuration + 0.1f);
        updateLabels();
    }

    void onRecordFrame(CCObject*) {
        auto obj = getPrimarySelected();
        if (!obj) {
            Notification::create("Select an object first!", NotificationIcon::Warning, 1.5f)->show();
            return;
        }

        RecordedKeyframe kf;
        kf.pos = obj->getPosition();
        kf.rotation = obj->getRotation();
        kf.scaleX = obj->getScaleX();
        kf.scaleY = obj->getScaleY();
        kf.duration = m_stepDuration;

        m_frames.push_back(kf);
        updateLabels();
        Notification::create(fmt::format("Recorded Frame #{}", m_frames.size()), NotificationIcon::Success, 1.0f)->show();
    }

    void onBake(CCObject*) {
        if (m_frames.size() < 2) {
            Notification::create("Record at least 2 frames!", NotificationIcon::Warning, 1.5f)->show();
            return;
        }

        auto editor = LevelEditorLayer::get();
        auto ui = EditorUI::get();
        if (!editor || !ui) return;

        // 1. Выделяем свободную группу для самого объекта (Target) и отдельную для кадров (Anim)
        int targetGroup = editor->getNextFreeGroupID({});
        int animGroup = editor->getNextFreeGroupID({targetGroup});

        if (ui->m_selectedObject) {
            ui->m_selectedObject->addToGroup(targetGroup);
        } else if (ui->m_selectedObjects) {
            for (auto* obj : CCArrayExt<GameObject*>(ui->m_selectedObjects)) {
                if (obj) obj->addToGroup(targetGroup);
            }
        }

        auto const& f0 = m_frames[0];
        std::string objStr;

        // 2. Генерируем нативные Keyframe-объекты (ID 3032)
        // 57 = Group ID (все стрелки обязаны быть в одной группе animGroup!)
        // 10 = Duration, 30 = Easing (1 = Ease In Out)
        // 373 = Keyframe Group ID, 374 = Index кадра
        for (size_t i = 0; i < m_frames.size(); ++i) {
            auto const& f = m_frames[i];
            float dRot = f.rotation - f0.rotation;
            float sX = (std::fabs(f0.scaleX) > 0.001f) ? (f.scaleX / f0.scaleX) : 1.f;
            float sY = (std::fabs(f0.scaleY) > 0.001f) ? (f.scaleY / f0.scaleY) : 1.f;

            objStr += fmt::format(
                "1,3032,2,{:.2f},3,{:.2f},6,{:.2f},128,{:.3f},129,{:.3f},57,{},10,{:.2f},30,1,373,{},374,{};",
                f.pos.x, f.pos.y, dRot, sX, sY, animGroup, f.duration, animGroup, i
            );
        }

        // 3. Генерируем Keyframe Animate триггер (ID 3033) левее 1-го кадра
        // 76 = Animation Group ID, 51 = Target Group ID, 71 = Parent ID
        objStr += fmt::format(
            "1,3033,2,{:.2f},3,{:.2f},76,{},51,{},71,{};",
            f0.pos.x - 60.f, f0.pos.y, animGroup, targetGroup, targetGroup
        );

        editor->createObjectsFromString(objStr, true, false);

        Notification::create(
            fmt::format("Baked {} frames! Obj G{}, Keyframes G{}", m_frames.size(), targetGroup, animGroup),
            NotificationIcon::Success, 2.5f
        )->show();

        m_frames.clear();
        updateLabels();
    }

    void onClose(CCObject*) {
        this->removeFromParent();
    }

public:
    static KeyframeHelperPanel* create() {
        auto ret = new KeyframeHelperPanel();
        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};
