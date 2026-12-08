#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>

using namespace geode::prelude;

class EyedropperLayer : public CCLayer {
protected:
    EditorUI* m_editorUI = nullptr;
    CCNode* m_previewBox = nullptr;
    CCLayerColor* m_swatch = nullptr;
    CCLabelBMFont* m_hexLabel = nullptr;
    ccColor3B m_currentColor = {255, 255, 255};

    bool init(EditorUI* ui) {
        if (!CCLayer::init()) return false;

        m_editorUI = ui;
        this->setID("eyedropper-layer"_spr);
        this->setTouchEnabled(true);
        this->setKeypadEnabled(true);

        // Плашка предпросмотра цвета рядом с курсором
        m_previewBox = CCNode::create();
        m_previewBox->setVisible(false);

        auto bg = CCLayerColor::create({20, 20, 20, 215}, 96.f, 34.f);
        bg->setPosition({-48.f, 0.f});
        m_previewBox->addChild(bg);

        m_swatch = CCLayerColor::create({255, 255, 255, 255}, 24.f, 24.f);
        m_swatch->setPosition({-43.f, 5.f});
        m_previewBox->addChild(m_swatch);

        m_hexLabel = CCLabelBMFont::create("#FFFFFF", "chatFont.fnt");
        m_hexLabel->setScale(0.65f);
        m_hexLabel->setAnchorPoint({0.f, 0.5f});
        m_hexLabel->setPosition({-14.f, 17.f});
        m_previewBox->addChild(m_hexLabel);

        this->addChild(m_previewBox, 10);

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto hint = CCLabelBMFont::create("Click or drag to pick color (ESC to cancel)", "bigFont.fnt");
        hint->setScale(0.45f);
        hint->setOpacity(210);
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
        if (m_editorUI) {
            m_editorUI->setVisible(true);
        }

        if (applyColor) {
            auto hex = fmt::format("#{:02X}{:02X}{:02X}", m_currentColor.r, m_currentColor.g, m_currentColor.b);
            clipboard::write(hex);

            auto editor = LevelEditorLayer::get();
            GameObject* obj = nullptr;

            if (m_editorUI) {
                obj = m_editorUI->m_selectedObject;
                if (!obj && m_editorUI->m_selectedObjects && m_editorUI->m_selectedObjects->count() > 0) {
                    obj = static_cast<GameObject*>(m_editorUI->m_selectedObjects->objectAtIndex(0));
                }
            }

            if (!obj || !editor) {
                Notification::create(fmt::format("Copied {} (no object selected)", hex), NotificationIcon::Info, 1.5f)->show();
            } else {
                int colorID = 0;
                if (obj->m_baseColor && obj->m_baseColor->m_colorID > 0) {
                    colorID = obj->m_baseColor->m_colorID;
                } else if (obj->m_detailColor && obj->m_detailColor->m_colorID > 0) {
                    colorID = obj->m_detailColor->m_colorID;
                }

                if (colorID <= 0) {
                    Notification::create(fmt::format("Copied {} (assign a color slot first!)", hex), NotificationIcon::Warning, 1.8f)->show();
                } else if (auto action = editor->m_levelSettings->m_effectManager->getColorAction(colorID)) {
                    action->m_fromColor = m_currentColor;
                    action->m_toColor = m_currentColor;
                    Notification::create(fmt::format("Color {} -> {}", colorID, hex), NotificationIcon::Success, 1.5f)->show();
                } else {
                    Notification::create(fmt::format("Copied {}", hex), NotificationIcon::Info, 1.2f)->show();
                }
            }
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
    static EyedropperLayer* create(EditorUI* ui) {
        auto ret = new EyedropperLayer();
        if (ret && ret->init(ui)) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

// Добавляем кнопку "Pick" прямо на главный экран редактора
class $modify(EyedropperEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        auto winSize = CCDirector::sharedDirector()->getWinSize();

        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        menu->setID("eyedropper-editor-menu"_spr);

        auto spr = ButtonSprite::create("Pick", "goldFont.fnt", "GJ_button_05.png", 0.75f);
        spr->setScale(0.6f);

        auto btn = CCMenuItemSpriteExtra::create(
            spr,
            this,
            menu_selector(EyedropperEditorUI::onOpenEyedropper)
        );
        btn->setID("eyedropper-editor-btn"_spr);
        // Размещаем сверху по центру-слева (между иконкой глаза и ползунком)
        btn->setPosition({winSize.width / 2.f - 105.f, winSize.height - 20.f});

        menu->addChild(btn);
        this->addChild(menu, 100);

        return true;
    }

    void onOpenEyedropper(CCObject*) {
        auto scene = CCDirector::sharedDirector()->getRunningScene();
        if (!scene || scene->getChildByID("eyedropper-layer"_spr)) return;

        this->setVisible(false);
        scene->addChild(EyedropperLayer::create(this), 9999);
    }
};
