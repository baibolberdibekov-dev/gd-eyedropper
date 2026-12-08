#pragma once
#include <Geode/Geode.hpp>
#include <queue>
#include <vector>
#include <string>
#include <cmath>
#include <algorithm>

#ifdef GEODE_IS_WINDOWS
#include <windows.h>
#include <commdlg.h>
#endif

using namespace geode::prelude;

struct QuadNode {
    int x, y, w, h;
    float r, g, b, a;
    double error;

    bool operator<(QuadNode const& other) const {
        return error < other.error;
    }
};

class VectorizerPopup : public FLAlertLayer {
protected:
    std::string m_selectedPath;
    bool m_isPicking = false;
    CCLabelBMFont* m_fileLbl = nullptr;
    Slider* m_limitSlider = nullptr;
    Slider* m_scaleSlider = nullptr;
    CCLabelBMFont* m_limitVal = nullptr;
    CCLabelBMFont* m_scaleVal = nullptr;

    static void rgbToGdHsv(float r, float g, float b, float& outH, float& outS, float& outV) {
        r /= 255.f; g /= 255.f; b /= 255.f;
        float mx = std::max({r, g, b});
        float mn = std::min({r, g, b});
        float d = mx - mn;
        outV = mx;
        outS = (mx > 0.0001f) ? (d / mx) : 0.f;
        float h = 0.f;
        if (d > 0.0001f) {
            if (mx == r)      h = 60.f * std::fmod((g - b) / d + 6.f, 6.f);
            else if (mx == g) h = 60.f * ((b - r) / d + 2.f);
            else              h = 60.f * ((r - g) / d + 4.f);
        }
        if (h > 180.f) h -= 360.f;
        outH = h;
    }

    static QuadNode evaluateRect(unsigned char const* data, int imgW, int bpp, int x, int y, int w, int h) {
        double sumR = 0, sumG = 0, sumB = 0, sumA = 0;
        double sumR2 = 0, sumG2 = 0, sumB2 = 0;
        int count = w * h;

        for (int py = y; py < y + h; ++py) {
            for (int px = x; px < x + w; ++px) {
                int idx = (py * imgW + px) * bpp;
                double r = data[idx];
                double g = data[idx + 1];
                double b = data[idx + 2];
                double a = (bpp == 4) ? data[idx + 3] : 255.0;

                sumR += r; sumG += g; sumB += b; sumA += a;
                sumR2 += r * r; sumG2 += g * g; sumB2 += b * b;
            }
        }

        double avgR = sumR / count;
        double avgG = sumG / count;
        double avgB = sumB / count;
        double avgA = sumA / count;

        double varR = std::max(0.0, sumR2 / count - avgR * avgR);
        double varG = std::max(0.0, sumG2 / count - avgG * avgG);
        double varB = std::max(0.0, sumB2 / count - avgB * avgB);

        // Взвешиваем ошибку по площади, чтобы крупные контрастные зоны дробились первыми
        double score = (varR + varG + varB) * std::pow(static_cast<double>(count), 0.65);

        return {x, y, w, h, static_cast<float>(avgR), static_cast<float>(avgG), static_cast<float>(avgB), static_cast<float>(avgA), score};
    }

    bool init() override {
        if (!FLAlertLayer::init(150)) return false;

        auto winSize = CCDirector::sharedDirector()->getWinSize();

        auto bg = CCScale9Sprite::create("GJ_square01.png");
        bg->setContentSize({370.f, 230.f});
        bg->setPosition(winSize / 2.f);
        m_mainLayer->addChild(bg);

        m_buttonMenu = CCMenu::create();
        m_buttonMenu->setPosition(winSize / 2.f);
        m_mainLayer->addChild(m_buttonMenu, 10);

        auto title = CCLabelBMFont::create("Image Vectorizer (Quadtree)", "goldFont.fnt");
        title->setScale(0.68f);
        title->setPosition({winSize.width / 2.f, winSize.height / 2.f + 92.f});
        m_mainLayer->addChild(title);

        m_fileLbl = CCLabelBMFont::create("No image selected", "chatFont.fnt");
        m_fileLbl->setScale(0.75f);
        m_fileLbl->setPosition({winSize.width / 2.f, winSize.height / 2.f + 56.f});
        m_mainLayer->addChild(m_fileLbl);

        auto pickSpr = ButtonSprite::create("Choose PNG / JPG", "goldFont.fnt", "GJ_button_04.png", 0.8f);
        pickSpr->setScale(0.65f);
        auto pickBtn = CCMenuItemSpriteExtra::create(pickSpr, this, menu_selector(VectorizerPopup::onPickFile));
        pickBtn->setPosition({0.f, 22.f});
        m_buttonMenu->addChild(pickBtn);

        // Ползунок лимита объектов
        auto lLbl = CCLabelBMFont::create("Max Objects", "bigFont.fnt");
        lLbl->setScale(0.38f);
        lLbl->setAnchorPoint({0.f, 0.5f});
        lLbl->setPosition({winSize.width / 2.f - 160.f, winSize.height / 2.f - 18.f});
        m_mainLayer->addChild(lLbl);

        m_limitSlider = Slider::create(this, menu_selector(VectorizerPopup::onSliderChanged));
        m_limitSlider->setValue(0.25f); // ~500 объектов
        m_limitSlider->setScale(0.7f);
        m_limitSlider->setPosition({winSize.width / 2.f + 15.f, winSize.height / 2.f - 18.f});
        m_mainLayer->addChild(m_limitSlider);

        m_limitVal = CCLabelBMFont::create("537", "goldFont.fnt");
        m_limitVal->setScale(0.45f);
        m_limitVal->setAnchorPoint({0.f, 0.5f});
        m_limitVal->setPosition({winSize.width / 2.f + 110.f, winSize.height / 2.f - 18.f});
        m_mainLayer->addChild(m_limitVal);

        // Ползунок размера
        auto sLbl = CCLabelBMFont::create("Art Size", "bigFont.fnt");
        sLbl->setScale(0.38f);
        sLbl->setAnchorPoint({0.f, 0.5f});
        sLbl->setPosition({winSize.width / 2.f - 160.f, winSize.height / 2.f - 52.f});
        m_mainLayer->addChild(sLbl);

        m_scaleSlider = Slider::create(this, menu_selector(VectorizerPopup::onSliderChanged));
        m_scaleSlider->setValue(0.4f);
        m_scaleSlider->setScale(0.7f);
        m_scaleSlider->setPosition({winSize.width / 2.f + 15.f, winSize.height / 2.f - 52.f});
        m_mainLayer->addChild(m_scaleSlider);

        m_scaleVal = CCLabelBMFont::create("240u", "goldFont.fnt");
        m_scaleVal->setScale(0.45f);
        m_scaleVal->setAnchorPoint({0.f, 0.5f});
        m_scaleVal->setPosition({winSize.width / 2.f + 110.f, winSize.height / 2.f - 52.f});
        m_mainLayer->addChild(m_scaleVal);

        onSliderChanged(nullptr);

        // Close & Generate
        auto cancelSpr = ButtonSprite::create("Close", "goldFont.fnt", "GJ_button_06.png", 0.8f);
        cancelSpr->setScale(0.75f);
        auto cancelBtn = CCMenuItemSpriteExtra::create(cancelSpr, this, menu_selector(VectorizerPopup::onClose));
        cancelBtn->setPosition({-75.f, -92.f});
        m_buttonMenu->addChild(cancelBtn);

        auto genSpr = ButtonSprite::create("Generate!", "goldFont.fnt", "GJ_button_01.png", 0.8f);
        genSpr->setScale(0.75f);
        auto genBtn = CCMenuItemSpriteExtra::create(genSpr, this, menu_selector(VectorizerPopup::onGenerate));
        genBtn->setPosition({75.f, -92.f});
        m_buttonMenu->addChild(genBtn);

        return true;
    }

    int getMaxObjects() {
        return 50 + static_cast<int>(m_limitSlider->getValue() * 1950.f);
    }

    float getArtWidth() {
        return 90.f + m_scaleSlider->getValue() * 450.f;
    }

    void onSliderChanged(CCObject*) {
        m_limitVal->setString(fmt::format("{}", getMaxObjects()).c_str());
        m_scaleVal->setString(fmt::format("{:.0f}u", getArtWidth()).c_str());
    }

    void onPickFile(CCObject*) {
#ifdef GEODE_IS_WINDOWS
        if (m_isPicking) return;
        m_isPicking = true;

        geode::Ref<VectorizerPopup> self = this;
        Loader::get()->queueInMainThread([self]() {
            char filename[MAX_PATH] = "";
            OPENFILENAMEA ofn = {};
            ofn.lStructSize = sizeof(ofn);
            ofn.hwndOwner = GetActiveWindow();
            ofn.lpstrFilter = "Images (*.png;*.jpg;*.jpeg)\0*.png;*.jpg;*.jpeg\0All Files (*.*)\0*.*\0";
            ofn.lpstrFile = filename;
            ofn.nMaxFile = MAX_PATH;
            ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

            if (GetOpenFileNameA(&ofn)) {
                self->m_selectedPath = filename;
                auto slash = self->m_selectedPath.find_last_of("\\/");
                std::string shortName = (slash != std::string::npos)
                    ? self->m_selectedPath.substr(slash + 1)
                    : self->m_selectedPath;
                if (self->m_fileLbl) {
                    self->m_fileLbl->setString(shortName.c_str());
                }
            }

            // Снимаем блокировку на следующем кадре, чтобы клик по "Отмена/Открыть" не провалился в кнопку
            Loader::get()->queueInMainThread([self]() {
                self->m_isPicking = false;
            });
        });
#endif
    }

    void onGenerate(CCObject*) {
        if (m_selectedPath.empty()) {
            Notification::create("Choose an image first!", NotificationIcon::Warning, 1.5f)->show();
            return;
        }

        CCImage img;
        if (!img.initWithImageFile(m_selectedPath.c_str())) {
            Notification::create("Failed to load image!", NotificationIcon::Error, 1.8f)->show();
            return;
        }

        int imgW = img.getWidth();
        int imgH = img.getHeight();
        int bpp = img.hasAlpha() ? 4 : 3;
        unsigned char const* data = img.getData();

        if (!data || imgW < 2 || imgH < 2) {
            Notification::create("Invalid image data!", NotificationIcon::Error, 1.5f)->show();
            return;
        }

        int maxObjs = getMaxObjects();
        std::priority_queue<QuadNode> pq;
        pq.push(evaluateRect(data, imgW, bpp, 0, 0, imgW, imgH));

        std::vector<QuadNode> finalLeaves;

        // Quadtree-разбиение до достижения лимита объектов
        while (!pq.empty() && static_cast<int>(pq.size() + finalLeaves.size()) < maxObjs) {
            QuadNode top = pq.top();
            pq.pop();

            if (top.w <= 2 || top.h <= 2 || top.error < 10.0) {
                finalLeaves.push_back(top);
                continue;
            }

            int hw = top.w / 2;
            int hh = top.h / 2;
            int rw = top.w - hw;
            int rh = top.h - hh;

            QuadNode children[4] = {
                evaluateRect(data, imgW, bpp, top.x,      top.y,      hw, hh),
                evaluateRect(data, imgW, bpp, top.x + hw, top.y,      rw, hh),
                evaluateRect(data, imgW, bpp, top.x,      top.y + hh, hw, rh),
                evaluateRect(data, imgW, bpp, top.x + hw, top.y + hh, rw, rh)
            };

            for (auto const& c : children) {
                if (c.a > 25.f) { // Пропускаем прозрачный фон
                    pq.push(c);
                }
            }
        }

        while (!pq.empty()) {
            auto top = pq.top();
            pq.pop();
            if (top.a > 25.f) finalLeaves.push_back(top);
        }

        auto editor = LevelEditorLayer::get();
        if (!editor) return;

        // Настраиваем цветовой канал 999 на чистый красный (#FF0000) для HSV-раскраски
        int baseColorID = 999;
        if (auto act = editor->m_levelSettings->m_effectManager->getColorAction(baseColorID)) {
            act->m_fromColor = {255, 0, 0};
            act->m_toColor = {255, 0, 0};
        }

        // Центр текущего экрана редактора
        auto winSize = CCDirector::sharedDirector()->getWinSize();
        CCPoint center = editor->m_objectLayer->convertToNodeSpace(winSize / 2.f);

        float targetW = getArtWidth();
        float pixelScale = targetW / static_cast<float>(imgW);
        float targetH = static_cast<float>(imgH) * pixelScale;

        std::string objStr;
        objStr.reserve(finalLeaves.size() * 75);

        for (auto const& leaf : finalLeaves) {
            float objX = center.x - targetW / 2.f + (leaf.x + leaf.w * 0.5f) * pixelScale;
            // Инвертируем Y, т.к. в картинках 0 сверху, а в GD снизу
            float objY = center.y + targetH / 2.f - (leaf.y + leaf.h * 0.5f) * pixelScale;

            float scaleX = (leaf.w * pixelScale) / 30.f;
            float scaleY = (leaf.h * pixelScale) / 30.f;

            float h, s, v;
            rgbToGdHsv(leaf.r, leaf.g, leaf.b, h, s, v);

            // 1=211 (белый квадрат 30x30), 21=ColorID, 41=1 (HSV вкл), 43=HSV строка
            objStr += fmt::format(
                "1,211,2,{:.2f},3,{:.2f},128,{:.3f},129,{:.3f},21,{},41,1,43,{:.1f}a{:.3f}a{:.3f}a0a0;",
                objX, objY, scaleX, scaleY, baseColorID, h, s, v
            );
        }

        editor->createObjectsFromString(objStr, true, false);
        Notification::create(
            fmt::format("Spawned {} objects! (Color 999 = Red)", finalLeaves.size()),
            NotificationIcon::Success, 2.5f
        )->show();

        this->removeFromParent();
    }

    void onClose(CCObject*) {
        this->removeFromParent();
    }

    void keyBackClicked() override {
        onClose(nullptr);
    }

public:
    static VectorizerPopup* create() {
        auto ret = new VectorizerPopup();
        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};
