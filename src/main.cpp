#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/utils/web.hpp>
#include <matjson.hpp>
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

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

static bool isSpikeOrHazard(GameObject* obj) {
    if (!obj) return false;
    auto t = obj->m_objectType;
    if (t == GameObjectType::Hazard || t == GameObjectType::AnimatedHazard) {
        return true;
    }
    int id = obj->m_objectID;
    switch (id) {
        case 8: case 9: case 10: case 39: case 103: case 104: case 105:
        case 243: case 667: case 744: case 1520: case 1715:
            return true;
        default:
            return false;
    }
}

class $modify(AutoPassPlayLayer, PlayLayer) {
    struct Fields {
        bool m_holding = false;
        float m_holdTimer = 0.f;
        float m_cooldown = 0.f;
        bool m_recordedDeath = false;
        std::vector<float> m_failedXs;
        unsigned int m_attemptCounter = 0;
    };

    void setBotHold(bool hold) {
        if (m_fields->m_holding == hold) return;
        m_fields->m_holding = hold;
        this->handleButton(hold, 1, true);
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        m_fields->m_holding = false;
        m_fields->m_holdTimer = 0.f;
        m_fields->m_cooldown = 0.f;
        m_fields->m_recordedDeath = false;
        ++m_fields->m_attemptCounter;
        this->handleButton(false, 1, true);
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        if (!g_autoPassEnabled || !m_player1 || m_hasCompletedLevel) {
            if (m_fields->m_holding) {
                setBotHold(false);
            }
            return;
        }

        if (m_player1->m_isDead) {
            if (m_fields->m_holding) {
                setBotHold(false);
            }
            if (!m_fields->m_recordedDeath) {
                m_fields->m_recordedDeath = true;
                m_fields->m_failedXs.push_back(m_player1->getPositionX());
            }
            return;
        }

        if (m_fields->m_cooldown > 0.f) {
            m_fields->m_cooldown -= dt;
        }

        if (m_fields->m_holdTimer > 0.f) {
            m_fields->m_holdTimer -= dt;
            if (m_fields->m_holdTimer <= 0.f) {
                setBotHold(false);
            }
        }

        auto pPos = m_player1->getPosition();

        // Verifica se ha historico de morte proximo daqui para variar o timing
        float xAdjust = 0.f;
        int nearDeaths = 0;
        for (float fx : m_fields->m_failedXs) {
            if (std::abs(fx - pPos.x) < 140.f) {
                ++nearDeaths;
            }
        }
        if (nearDeaths > 0) {
            int pattern = (nearDeaths + static_cast<int>(m_fields->m_attemptCounter)) % 4;
            if (pattern == 1) xAdjust = -22.f;      // pula mais cedo
            else if (pattern == 2) xAdjust = 18.f; // espera um pouco mais
            else if (pattern == 3) xAdjust = -35.f;
        }

        float speedMult = 1.0f;
        if (m_player1->m_playerSpeed > 0.f) {
            speedMult = std::clamp(m_player1->m_playerSpeed, 0.7f, 2.2f);
        }

        float lookahead = 105.f * speedMult + xAdjust;
        lookahead = std::clamp(lookahead, 55.f, 210.f);

        bool dangerAhead = false;
        bool hazardBelow = false;
        bool hazardAbove = false;
        bool orbAhead = false;
        float nearestHazardDx = lookahead;

        if (m_objects) {
            for (int i = 0; i < m_objects->count(); ++i) {
                auto obj = static_cast<GameObject*>(m_objects->objectAtIndex(i));
                if (!obj || obj->m_isGroupDisabled) continue;

                float dx = obj->getPositionX() - pPos.x;
                if (dx < -15.f || dx > lookahead + 30.f) continue;

                float dy = obj->getPositionY() - pPos.y;

                if (isSpikeOrHazard(obj)) {
                    if (dx > 0.f && dx < lookahead && std::abs(dy) < 48.f) {
                        dangerAhead = true;
                        nearestHazardDx = std::min(nearestHazardDx, dx);
                    }
                    if (dy < 0.f && dy > -75.f && dx > -10.f && dx < 95.f * speedMult) {
                        hazardBelow = true;
                    }
                    if (dy > 0.f && dy < 75.f && dx > -10.f && dx < 95.f * speedMult) {
                        hazardAbove = true;
                    }
                } else {
                    auto t = obj->m_objectType;
                    if (
                        t == GameObjectType::YellowJumpRing ||
                        t == GameObjectType::PinkJumpRing ||
                        t == GameObjectType::RedJumpRing ||
                        t == GameObjectType::GravityRing ||
                        t == GameObjectType::GreenRing ||
                        t == GameObjectType::DashRing
                    ) {
                        if (dx > 0.f && dx < 55.f * speedMult && std::abs(dy) < 42.f) {
                            orbAhead = true;
                        }
                    }
                }
            }
        }

        if (m_player1->m_isShip || m_player1->m_isBird) {
            if (hazardAbove && !hazardBelow) {
                setBotHold(false);
            } else if (hazardBelow || (pPos.y < 135.f && !hazardAbove)) {
                setBotHold(true);
                m_fields->m_holdTimer = 0.06f + (nearDeaths % 3) * 0.02f;
            } else if (pPos.y > 255.f) {
                setBotHold(false);
            }
        } else if (m_player1->m_isDart) {
            if (hazardAbove && !hazardBelow) {
                setBotHold(false);
            } else if (hazardBelow || (pPos.y < 135.f && !hazardAbove)) {
                setBotHold(true);
                m_fields->m_holdTimer = 0.05f + (nearDeaths % 3) * 0.015f;
            } else if (pPos.y > 245.f) {
                setBotHold(false);
            }
        } else if (m_player1->m_isSwing) {
            if ((dangerAhead || hazardBelow) && m_fields->m_cooldown <= 0.f) {
                setBotHold(true);
                m_fields->m_holdTimer = 0.05f;
                m_fields->m_cooldown = 0.14f;
            }
        } else {
            // Cube, Ball, Robot, Spider
            if (orbAhead && m_fields->m_cooldown <= 0.f) {
                setBotHold(true);
                m_fields->m_holdTimer = 0.06f;
                m_fields->m_cooldown = 0.10f;
            } else if (dangerAhead && m_player1->m_isOnGround && m_fields->m_cooldown <= 0.f) {
                float distRatio = std::clamp(nearestHazardDx / std::max(lookahead, 1.f), 0.2f, 1.0f);
                float baseHold = m_player1->m_isRobot ? (0.12f + 0.10f * distRatio) : (0.04f + 0.05f * distRatio);
                setBotHold(true);
                m_fields->m_holdTimer = baseHold;
                m_fields->m_cooldown = 0.12f;
            }
        }
    }
};

class $modify(AutoPassPauseLayer, PauseLayer) {
    struct Fields {
        CCMenuItemSpriteExtra* m_toggleBtn = nullptr;
        async::TaskHolder<web::WebResponse> m_aiListener;
    };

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
        m_fields->m_toggleBtn = CCMenuItemSpriteExtra::create(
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

        menu->addChild(m_fields->m_toggleBtn);
        menu->addChild(aiBtn);
        menu->updateLayout();
        this->addChild(menu);
    }

    void onToggleAutoPass(CCObject*) {
        g_autoPassEnabled = !g_autoPassEnabled;
        Mod::get()->setSettingValue("auto-pass-enabled", g_autoPassEnabled);

        if (m_fields->m_toggleBtn) {
            auto spr = ButtonSprite::create(
                g_autoPassEnabled ? "Auto Pass: ON" : "Auto Pass: OFF",
                "goldFont.fnt",
                g_autoPassEnabled ? "GJ_button_01.png" : "GJ_button_06.png",
                0.7f
            );
            spr->setScale(0.65f);
            m_fields->m_toggleBtn->setNormalImage(spr);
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

        m_fields->m_aiListener.spawn(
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
