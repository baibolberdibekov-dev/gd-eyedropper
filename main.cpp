#include <Geode/Geode.hpp>
#include <Geode/modify/ColorSelectPopup.hpp>
#include <vector>

using namespace geode::prelude;

class EyedropperLayer : public CCLayer {
protected:
    ColorSelectPopup* m_popup = nullptr;
    std::vector<CCNode*> m_hiddenNodes;
    CCNode* m_previewBox = nullptr;
    CCLayerColor* m_swatch = nullptr;
    CCLabelBMFont* m_hexLabel = nullptr;
    ccColor3B m_currentColor = {255, 255, 255};

    bool init(ColorSelectPopup* popup, std::vector<CCNode*> hiddenNodes) {
        if (!CCLayer::init()) return false;

        m_popup = popup;
        m_hiddenNodes = std::move(hiddenNodes);
        this->setTouchEnabled(true);
        this->setKeypadEnabled(true);

        // Плашка предпросмотра цвета
        m_previewBox = CCNode::create();
        m_previewBox->setVisible(false);

        auto bg = CCLayerColor::create({20, 20, 20, 210}, 92.f, 34.f);
        bg->setPosition({-46.f, 0.f});
        m_previewBox->addChild(bg);

        m_swatch = CCLayerColor::create({255, 255, 255, 255}, 24.f, 24.f);
        m_swatch->setPosition({-41.f, 5.f});
        m_previewBox->addChild(m_swatch);

        m_hexLabel = CCLabelBMFont::create("#FFFFFF", "chatFont.fnt");
        m_hexLabel->setScale(0.65f);
        m_hexLabel->setAnchorPoint({0.f, 0.5f});
        m_hexLabel->setPosition({-12.f, 17.f});
        m_previewBox->addChild(m_hexLabel);

        this->addChild(m_previewBox, 10);

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto hint = CCLabelBMFont::create("Click or drag to pick color (ESC to cancel)", "bigFont.fnt");
        hint->setScale(0.45f);
        hint->setOpacity(200);
        hint->setPosition({winSize.width / 2.f, winSize.height - 22.f});
        this->addChild(hint, 10);

        return true;
    }

    void registerWithTouchDispatcher() override {
        CCTouchDispatcher::get()->addTargetedDelegate(this, -512, true);
    }

    ccColor3B readPixelAt(CCPoint glPos) {
        auto glView = CCEGLView::sharedOpenGLView();
        auto viewPort = glView->getViewPortRect();
        auto frameSize = glView->getFrameSize();

        GLint px = static_cast<GLint>(viewPort.origin.x + glPos.x * glView->getScaleX());
        GLint py = static_cast<GLint>(viewPort.origin.y + glPos.y * glView->getScaleY());

        px = std::clamp(px, 0, static_cast<GLint>(frameSize.width) - 1);
        py = std::clamp(py, 0, static_cast<GLint>(frameSize.height) - 1);

        GLubyte pixel[4] = {255, 255, 255, 255};
        glReadPixels(px, py, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);

        return {pixel[0], pixel[1], pixel[2]};
    }

    void updatePreview(CCPoint pos) {
        m_currentColor = readPixelAt(pos);
        m_swatch->setColor(m_currentColor);

        auto hex = fmt::format("#{:02X}{:02X}{:02X}", m_currentColor.r, m_currentColor.g, m_currentColor.b);
        m_hexLabel->setString(hex.c_str());

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        float offsetY = (pos.y > winSize.height - 60.f) ? -55.f : 25.f;
        m_previewBox->setPosition({pos.x, pos.y + offsetY});
        m_previewBox->setVisible(true);
    }

    void finish(bool applyColor) {
        // Возвращаем все скрытые окна (SELECT COLOR, список слотов и т.д.)
        for (auto* node : m_hiddenNodes) {
            if (node) node->setVisible(true);
        }

        if (m_popup && applyColor) {
            if (m_popup->m_colorPicker) {
                m_popup->m_colorPicker->setColorValue(m_currentColor);
            }
            m_popup->colorValueChanged(m_currentColor);

            auto hex = fmt::format("#{:02X}{:02X}{:02X}", m_currentColor.r, m_currentColor.g, m_currentColor.b);
            clipboard::write(hex);
            Notification::create(fmt::format("Picked {}", hex), NotificationIcon::Success, 1.2f)->show();
        }

        this->removeFromParent();
    }

    bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
        updatePreview(touch->getLocation());
        return true;
    }

    void ccTouchMoved(CCTouch* touch, CCEvent*) override {
        updatePreview(touch->getLocation());
    }

    void ccTouchEnded(CCTouch* touch, CCEvent*) override {
        m_currentColor = readPixelAt(touch->getLocation());
        finish(true);
    }

    void ccTouchCancelled(CCTouch*, CCEvent*) override {
        finish(false);
    }

    void keyBackClicked() override {
        finish(false);
    }

public:
    static EyedropperLayer* create(ColorSelectPopup* popup, std::vector<CCNode*> hiddenNodes) {
        auto ret = new EyedropperLayer();
        if (ret && ret->init(popup, std::move(hiddenNodes))) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

class $modify(EyedropperColorPopup, ColorSelectPopup) {
    bool init(EffectGameObject* effect, CCArray* array, ColorAction* action) {
        if (!ColorSelectPopup::init(effect, array, action)) return false;

        auto winSize = CCDirector::sharedDirector()->getWinSize();

        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        menu->setID("eyedropper-menu"_spr);

        auto spr = ButtonSprite::create("Pick", "goldFont.fnt", "GJ_button_05.png", 0.75f);
        spr->setScale(0.75f);

        auto btn = CCMenuItemSpriteExtra::create(
            spr,
            this,
            menu_selector(EyedropperColorPopup::onStartEyedropper)
        );
        btn->setID("eyedropper-btn"_spr);
        btn->setPosition({winSize.width / 2.f + 125.f, winSize.height / 2.f - 105.f});

        menu->addChild(btn);
        // Добавляем поверх всего окна, чтобы Better Picker не перекрывал кнопку
        this->addChild(menu, 100);

        return true;
    }

    void onStartEyedropper(CCObject*) {
        auto scene = CCDirector::sharedDirector()->getRunningScene();
        if (!scene) return;

        // Скрываем все открытые окна поверх редактора, оставляя сам уровень видимым
        auto editor = LevelEditorLayer::get();
        std::vector<CCNode*> hiddenNodes;

        for (auto* child : CCArrayExt<CCNode*>(scene->getChildren())) {
            if (child == editor) continue;
            if (child->isVisible()) {
                child->setVisible(false);
                hiddenNodes.push_back(child);
            }
        }

        auto picker = EyedropperLayer::create(this, std::move(hiddenNodes));
        scene->addChild(picker, 9999);
    }
};
