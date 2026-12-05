#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/utils/web.hpp>
#include <matjson.hpp>
#include <cmath>
#include <string>

using namespace geode::prelude;

static bool g_autoPassEnabled = false;

static std::string trimStr(std::string s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\n' || s.front() == '\r' || s.front() == '\t')) {
        s.erase(s.begin());
    }
    while (!s.empty() && (s.back() == ' ' || s.back() == '\n' || s.back() == '\r' || s.back() == '\t')) {
        s.pop_back();
    }
    return s;
}

class $modify(AutoPassPlayLayer, PlayLayer) {
    struct Fields {
        bool m_holding = false;
        float m_holdTimer = 0.f;
    };

    void setBotHold(bool hold) {
        if (m_fields->m_holding == hold) return;
        m_fields->m_holding = hold;
        if (hold) {
            this->pushButton(1, true);
        } else {
            this->releaseButton(1, true);
        }
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        if (!g_autoPassEnabled || !m_player1 || m_player1->m_isDead || m_hasCompletedLevel) {
            if (m_fields->m_holding) {
                setBotHold(false);
            }
            return;
        }

        if (m_fields->m_holdTimer > 0.f) {
            m_fields->m_holdTimer -= dt;
            if (m_fields->m_holdTimer <= 0.f) {
                setBotHold(false);
            }
        }

        auto pPos = m_player1->getPosition();
        bool dangerAhead = false;
        bool hazardBelow = false;
        bool hazardAbove = false;
        bool orbAhead = false;

        if (m_objects) {
            for (int i = 0; i < m_objects->count(); ++i) {
                auto obj = static_cast<GameObject*>(m_objects->objectAtIndex(i));
                if (!obj || obj->m_isGroupDisabled) continue;

                float dx = obj->getPositionX() - pPos.x;
                if (dx < -10.f || dx > 115.f) continue;

                float dy = obj->getPositionY() - pPos.y;
                auto type = obj->m_objectType;

                if (type == GameObjectType::Hazard || type == GameObjectType::AnimatedHazard) {
                    if (dx > 0.f && dx < 95.f && std::abs(dy) < 42.f) {
                        dangerAhead = true;
                    }
                    if (dy < 0.f && dy > -65.f && dx > -5.f && dx < 85.f) {
                        hazardBelow = true;
                    }
                    if (dy > 0.f && dy < 65.f && dx > -5.f && dx < 85.f) {
                        hazardAbove = true;
                    }
                } else if (
                    type == GameObjectType::YellowJumpRing ||
                    type == GameObjectType::PinkJumpRing ||
                    type == GameObjectType::RedJumpRing ||
                    type == GameObjectType::GravityRing ||
                    type == GameObjectType::GreenRing ||
                    type == GameObjectType::DashRing
                ) {
                    if (dx > 0.f && dx < 45.f && std::abs(dy) < 35.f) {
                        orbAhead = true;
                    }
                }
            }
        }

        // Controle por gamemode ativo
        if (m_player1->m_isShip || m_player1->m_isBird) {
            // Nave / UFO: mantem altitude segura longe de espinhos
            if (hazardBelow || pPos.y < 145.f) {
                setBotHold(true);
                m_fields->m_holdTimer = 0.08f;
            } else if (hazardAbove || pPos.y > 260.f) {
                setBotHold(false);
            }
        } else if (m_player1->m_isDart) {
            // Wave: alterna subida e descida desviando de perigos
            if (hazardBelow || pPos.y < 140.f) {
                setBotHold(true);
                m_fields->m_holdTimer = 0.07f;
            } else if (hazardAbove || pPos.y > 250.f) {
                setBotHold(false);
            }
        } else if (m_player1->m_isSwing) {
            if (dangerAhead && m_fields->m_holdTimer <= 0.f) {
                setBotHold(true);
                m_fields->m_holdTimer = 0.05f;
            }
        } else {
            // Cube, Ball, Robot, Spider: pula/troca gravidade quando ha perigo ou orb na frente
            if ((dangerAhead || orbAhead) && (m_player1->m_isOnGround || orbAhead)) {
                setBotHold(true);
                m_fields->m_holdTimer = m_player1->m_isRobot ? 0.16f : 0.06f;
            }
        }
    }
};

class $modify(AutoPassPauseLayer, PauseLayer) {
    CCMenuItemSpriteExtra* m_toggleBtn = nullptr;
    async::TaskHolder<web::WebResponse> m_aiListener;

    void customSetup() {
        PauseLayer::customSetup();

        g_autoPassEnabled = Mod::get()->getSettingValue<bool>("auto-pass-enabled");

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto menu = CCMenu::create();
        menu->setPosition({winSize.width / 2.f, 36.f});
        menu->setContentSize({winSize.width - 60.f, 36.f});
        menu->setLayout(RowLayout::create()->setGap(12.f));

        auto spr = ButtonSprite::create(
            g_autoPassEnabled ? "Auto Pass: ON" : "Auto Pass: OFF",
            "goldFont.fnt",
            g_autoPassEnabled ? "GJ_button_01.png" : "GJ_button_06.png",
            0.7f
        );
        spr->setScale(0.65f);
        m_toggleBtn = CCMenuItemSpriteExtra::create(
            spr,
            this,
            menu_selector(AutoPassPauseLayer::onToggleAutoPass)
        );

        auto aiSpr = ButtonSprite::create("Dica IA", "goldFont.fnt", "GJ_button_04.png", 0.7f);
        aiSpr->setScale(0.65f);
        auto aiBtn = CCMenuItemSpriteExtra::create(
            aiSpr,
            this,
            menu_selector(AutoPassPauseLayer::onAskGeminiTip)
        );

        menu->addChild(m_toggleBtn);
        menu->addChild(aiBtn);
        menu->updateLayout();
        this->addChild(menu);
    }

    void onToggleAutoPass(CCObject*) {
        g_autoPassEnabled = !g_autoPassEnabled;
        Mod::get()->setSettingValue("auto-pass-enabled", g_autoPassEnabled);

        if (m_toggleBtn) {
            auto spr = ButtonSprite::create(
                g_autoPassEnabled ? "Auto Pass: ON" : "Auto Pass: OFF",
                "goldFont.fnt",
                g_autoPassEnabled ? "GJ_button_01.png" : "GJ_button_06.png",
                0.7f
            );
            spr->setScale(0.65f);
            m_toggleBtn->setNormalImage(spr);
        }

        Notification::create(
            g_autoPassEnabled ? "Auto Pass ATIVADO!" : "Auto Pass DESATIVADO!",
            g_autoPassEnabled ? NotificationIcon::Success : NotificationIcon::Info,
            1.0f
        )->show();
    }

    void onAskGeminiTip(CCObject*) {
        auto apiKey = trimStr(Mod::get()->getSettingValue<std::string>("gemini-api-key"));
        auto model = trimStr(Mod::get()->getSettingValue<std::string>("gemini-model"));
        if (model.empty()) model = "gemini-2.5-flash";

        if (apiKey.empty()) {
            Notification::create("Coloque sua Gemini API Key nas Settings do mod!", NotificationIcon::Warning, 1.5f)->show();
            return;
        }

        std::string levelName = "Nivel atual";
        if (auto pl = PlayLayer::get(); pl && pl->m_level) {
            levelName = pl->m_level->m_levelName;
        }

        Notification::create("Consultando Gemini...", NotificationIcon::Info, 1.0f)->show();

        auto parts = matjson::Value::array();
        parts.push(matjson::makeObject({
            {"text", fmt::format("De uma dica curta em 1 frase em portugues para passar a fase '{}' no Geometry Dash.", levelName)}
        }));

        auto contents = matjson::Value::array();
        contents.push(matjson::makeObject({{"parts", parts}}));

        matjson::Value body = matjson::makeObject({{"contents", contents}});

        std::string url = fmt::format(
            "https://generativelanguage.googleapis.com/v1beta/models/{}:generateContent?key={}",
            model,
            apiKey
        );

        auto req = web::WebRequest();
        req.header("Content-Type", "application/json");
        req.bodyJSON(body);

        m_aiListener.spawn(
            req.post(url),
            [](web::WebResponse res) {
                if (!res.ok()) {
                    Notification::create(fmt::format("Erro Gemini ({})", res.code()), NotificationIcon::Error, 1.5f)->show();
                    return;
                }
                auto parsed = res.json().unwrapOr(matjson::Value());
                auto tip = parsed["candidates"][0]["content"]["parts"][0]["text"].asString().unwrapOr("Sem resposta.");
                FLAlertLayer::create("Dica da IA (Gemini)", tip, "OK")->show();
            }
        );
    }
};
