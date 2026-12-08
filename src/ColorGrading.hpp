#pragma once
#include <Geode/Geode.hpp>
#include <unordered_map>
#include <cmath>
#include <algorithm>

using namespace geode::prelude;

class ColorGradingPopup : public FLAlertLayer {
protected:
    std::unordered_map<int, ccColor3B> m_originals;

    Slider* m_hueSlider = nullptr;
    Slider* m_satSlider = nullptr;
    Slider* m_briSlider = nullptr;
    Slider* m_conSlider = nullptr;
    Slider* m_tmpSlider = nullptr;

    CCLabelBMFont* m_hueVal = nullptr;
    CCLabelBMFont* m_satVal = nullptr;
    CCLabelBMFont* m_briVal = nullptr;
    CCLabelBMFont* m_conVal = nullptr;
    CCLabelBMFont* m_tmpVal = nullptr;

    static void rgbToHsv(float r, float g, float b, float& h, float& s, float& v) {
        float mx = std::max({r, g, b});
        float mn = std::min({r, g, b});
        float d = mx - mn;
        v = mx;
        s = (mx > 0.0001f) ? (d / mx) : 0.f;
        if (d < 0.0001f) {
            h = 0.f;
        } else if (mx == r) {
            h = 60.f * std::fmod((g - b) / d + 6.f, 6.f);
        } else if (mx == g) {
            h = 60.f * ((b - r) / d + 2.f);
        } else {
            h = 60.f * ((r - g) / d + 4.f);
        }
    }

    static void hsvToRgb(float h, float s, float v, float& r, float& g, float& b) {
        h = std::fmod(h + 360.f, 360.f);
        float c = v * s;
        float x = c * (1.f - std::fabs(std::fmod(h / 60.f, 2.f) - 1.f));
        float m = v - c;
        if (h < 60.f)       { r = c; g = x; b = 0; }
        else if (h < 120.f) { r = x; g = c; b = 0; }
        else if (h < 180.f) { r = 0; g = c; b = x; }
        else if (h < 240.f) { r = 0; g = x; b = c; }
        else if (h < 300.f) { r = x; g = 0; b = c; }
        else                { r = c; g = 0; b = x; }
        r += m; g += m; b += m;
    }

    ccColor3B applyGrading(ccColor3B orig, float hueShift, float satMult, float briAdd, float conMult, float tempShift) {
        float r = orig.r / 255.f;
        float g = orig.g / 255.f;
        float b = orig.b / 255.f;

        // 1. Hue & Saturation
        float h, s, v;
        rgbToHsv(r, g, b, h, s, v);
        h = std::fmod(h + hueShift + 360.f, 360.f);
        s = std::clamp(s * satMult, 0.f, 1.f);
        hsvToRgb(h, s, v, r, g, b);

        // 2. Temperature (теплее / холоднее)
        r += tempShift * 0.25f;
        b -= tempShift * 0.25f;

        // 3. Contrast & Brightness
        r = (r - 0.5f) * conMult + 0.5f + briAdd;
        g = (g - 0.5f) * conMult + 0.5f + briAdd;
        b = (b - 0.5f) * conMult + 0.5f + briAdd;

        return {
            static_cast<GLubyte>(std::clamp(r, 0.f, 1.f) * 255.f),
            static_cast<GLubyte>(std::clamp(g, 0.f, 1.f) * 255.f),
            static_cast<GLubyte>(std::clamp(b, 0.f, 1.f) * 255.f)
        };
    }

    void collectUsedChannels() {
        auto editor = LevelEditorLayer::get();
        if (!editor || !editor->m_levelSettings || !editor->m_levelSettings->m_effectManager) return;
        auto effectMgr = editor->m_levelSettings->m_effectManager;

        // Стандартные каналы фона, земли и линий
        int specialIDs[] = {1000, 1001, 1002, 1003, 1004, 1009, 1013, 1014};
        for (int id : specialIDs) {
            if (auto act = effectMgr->getColorAction(id)) {
                m_originals[id] = act->m_fromColor;
            }
        }

        // Все каналы, реально используемые объектами уровня
        if (editor->m_objects) {
            for (auto* obj : CCArrayExt<GameObject*>(editor->m_objects)) {
                if (!obj) continue;
                if (obj->m_baseColor && obj->m_baseColor->m_colorID > 0 && obj->m_baseColor->m_colorID < 1000) {
                    int id = obj->m_baseColor->m_colorID;
                    if (!m_originals.contains(id)) {
                        if (auto act = effectMgr->getColorAction(id)) {
                            m_originals[id] = act->m_fromColor;
                        }
                    }
                }
                if (obj->m_detailColor && obj->m_detailColor->m_colorID > 0 && obj->m_detailColor->m_colorID < 1000) {
                    int id = obj->m_detailColor->m_colorID;
                    if (!m_originals.contains(id)) {
                        if (auto act = effectMgr->getColorAction(id)) {
                            m_originals[id] = act->m_fromColor;
                        }
                    }
                }
            }
        }
    }

    void addSliderRow(const char* title, float y, Slider*& outSlider, CCLabelBMFont*& outVal) {
        auto winSize = CCDirector::sharedDirector()->getWinSize();

        auto lbl = CCLabelBMFont::create(title, "bigFont.fnt");
        lbl->setScale(0.4f);
        lbl->setAnchorPoint({0.f, 0.5f});
        lbl->setPosition({winSize.width / 2.f - 160.f, y});
        m_mainLayer->addChild(lbl);

        outSlider = Slider::create(this, menu_selector(ColorGradingPopup::onSliderChanged));
        outSlider->setValue(0.5f);
        outSlider->setScale(0.75f);
        outSlider->setPosition({winSize.width / 2.f + 15.f, y});
        m_mainLayer->addChild(outSlider);

        outVal = CCLabelBMFont::create("0", "goldFont.fnt");
        outVal->setScale(0.45f);
        outVal->setAnchorPoint({0.f, 0.5f});
        outVal->setPosition({winSize.width / 2.f + 115.f, y});
        m_mainLayer->addChild(outVal);
    }

    bool init() override {
        if (!FLAlertLayer::init(130)) return false;

        collectUsedChannels();

        auto winSize = CCDirector::sharedDirector()->getWinSize();

        auto bg = CCScale9Sprite::create("GJ_square01.png");
        bg->setContentSize({370.f, 250.f});
        bg->setPosition(winSize / 2.f);
        m_mainLayer->addChild(bg);
        m_buttonMenu = CCMenu::create();
        m_buttonMenu->setPosition(winSize / 2.f);
        m_mainLayer->addChild(m_buttonMenu, 10);

        auto title = CCLabelBMFont::create(
            fmt::format("Color Grading ({} channels)", m_originals.size()).c_str(),
            "goldFont.fnt"
        );
        title->setScale(0.7f);
        title->setPosition({winSize.width / 2.f, winSize.height / 2.f + 102.f});
        m_mainLayer->addChild(title);

        float cy = winSize.height / 2.f;
        addSliderRow("Hue",         cy + 62.f, m_hueSlider, m_hueVal);
        addSliderRow("Saturation",  cy + 30.f, m_satSlider, m_satVal);
        addSliderRow("Brightness",  cy - 2.f,  m_briSlider, m_briVal);
        addSliderRow("Contrast",    cy - 34.f, m_conSlider, m_conVal);
        addSliderRow("Temp",        cy - 66.f, m_tmpSlider, m_tmpVal);

        // Кнопки Cancel / Reset / Apply
        auto cancelSpr = ButtonSprite::create("Cancel", "goldFont.fnt", "GJ_button_06.png", 0.8f);
        cancelSpr->setScale(0.75f);
        auto cancelBtn = CCMenuItemSpriteExtra::create(cancelSpr, this, menu_selector(ColorGradingPopup::onCancel));
        cancelBtn->setPosition({-100.f, -102.f});
        m_buttonMenu->addChild(cancelBtn);

        auto resetSpr = ButtonSprite::create("Reset", "goldFont.fnt", "GJ_button_04.png", 0.8f);
        resetSpr->setScale(0.75f);
        auto resetBtn = CCMenuItemSpriteExtra::create(resetSpr, this, menu_selector(ColorGradingPopup::onReset));
        resetBtn->setPosition({0.f, -102.f});
        m_buttonMenu->addChild(resetBtn);

        auto applySpr = ButtonSprite::create("Apply", "goldFont.fnt", "GJ_button_01.png", 0.8f);
        applySpr->setScale(0.75f);
        auto applyBtn = CCMenuItemSpriteExtra::create(applySpr, this, menu_selector(ColorGradingPopup::onApply));
        applyBtn->setPosition({100.f, -102.f});
        m_buttonMenu->addChild(applyBtn);

        return true;
    }

    void onSliderChanged(CCObject*) {
        float hueShift  = (m_hueSlider->getValue() - 0.5f) * 360.f;      // -180 .. +180
        float satMult   = m_satSlider->getValue() * 2.f;                 // 0.0 .. 2.0
        float briAdd    = (m_briSlider->getValue() - 0.5f) * 1.0f;       // -0.5 .. +0.5
        float conMult   = 0.2f + m_conSlider->getValue() * 1.6f;         // 0.2 .. 1.8
        float tempShift = (m_tmpSlider->getValue() - 0.5f) * 2.f;        // -1.0 .. +1.0

        m_hueVal->setString(fmt::format("{:+.0f}", hueShift).c_str());
        m_satVal->setString(fmt::format("{:.0f}%", satMult * 100.f).c_str());
        m_briVal->setString(fmt::format("{:+.0f}%", briAdd * 100.f).c_str());
        m_conVal->setString(fmt::format("{:.0f}%", conMult * 100.f).c_str());
        m_tmpVal->setString(fmt::format("{:+.0f}%", tempShift * 100.f).c_str());

        auto editor = LevelEditorLayer::get();
        if (!editor || !editor->m_levelSettings || !editor->m_levelSettings->m_effectManager) return;
        auto effectMgr = editor->m_levelSettings->m_effectManager;

        for (auto const& [id, orig] : m_originals) {
            if (auto act = effectMgr->getColorAction(id)) {
                auto graded = applyGrading(orig, hueShift, satMult, briAdd, conMult, tempShift);
                act->m_fromColor = graded;
                act->m_toColor = graded;
            }
        }
    }

    void restoreOriginals() {
        auto editor = LevelEditorLayer::get();
        if (!editor || !editor->m_levelSettings || !editor->m_levelSettings->m_effectManager) return;
        auto effectMgr = editor->m_levelSettings->m_effectManager;

        for (auto const& [id, orig] : m_originals) {
            if (auto act = effectMgr->getColorAction(id)) {
                act->m_fromColor = orig;
                act->m_toColor = orig;
            }
        }
    }

    void onReset(CCObject*) {
        m_hueSlider->setValue(0.5f);
        m_satSlider->setValue(0.5f);
        m_briSlider->setValue(0.5f);
        m_conSlider->setValue(0.5f);
        m_tmpSlider->setValue(0.5f);
        onSliderChanged(nullptr);
    }

    void onCancel(CCObject*) {
        restoreOriginals();
        this->removeFromParent();
    }

    void onApply(CCObject*) {
        Notification::create("Color Grading applied!", NotificationIcon::Success, 1.2f)->show();
        this->removeFromParent();
    }

    void keyBackClicked() override {
        onCancel(nullptr);
    }

public:
    static ColorGradingPopup* create() {
        auto ret = new ColorGradingPopup();
        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};
