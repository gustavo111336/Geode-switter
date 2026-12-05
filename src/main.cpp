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

enum class HitboxKind {
    None,
    RedDanger,   // Vermelho = Perigo (espinhos, serras, hazards)
    BlueBlock,   // Azul = Bloco / plataforma / torre / degrau
    GreenOrb     // Verde = Orb / jump ring
};

static std::string trimStr(std::string s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\n' || s.front() == '\r' || s.front() == '\t')) {
        s.erase(s.begin());
    }
    while (!s.empty() && (s.back() == ' ' || s.back() == '\n' || s.back() == '\r' || s.back() == '\t')) {
        s.pop_back();
    }
    return s;
}

static HitboxKind classifyObjectHitbox(GameObject* obj) {
    if (!obj) return HitboxKind::None;

    auto t = obj->m_objectType;
    if (t == GameObjectType::Hazard || t == GameObjectType::AnimatedHazard) {
        return HitboxKind::RedDanger;
    }
    if (
        t == GameObjectType::YellowJumpRing ||
        t == GameObjectType::PinkJumpRing ||
        t == GameObjectType::RedJumpRing ||
        t == GameObjectType::GravityRing ||
        t == GameObjectType::GreenRing ||
        t == GameObjectType::DashRing
    ) {
        return HitboxKind::GreenOrb;
    }
    if (t == GameObjectType::Solid) {
        return HitboxKind::BlueBlock;
    }

    int id = obj->m_objectID;
    switch (id) {
        // Espinhos e hazards comuns
        case 8: case 9: case 10: case 39: case 103: case 104: case 105:
        case 243: case 667: case 744: case 1520: case 1715:
            return HitboxKind::RedDanger;
        // Orbs comuns
        case 36: case 84: case 141: case 1022: case 1333: case 1704:
            return HitboxKind::GreenOrb;
        // Blocos solidos comuns (torres, pisos, degraus)
        case 1: case 2: case 3: case 4: case 5: case 6: case 7:
            return HitboxKind::BlueBlock;
        default:
            return HitboxKind::None;
    }
}

struct LearnedSpot {
    float x = 0.f;
    float offset = 0.f;
    int fails = 0;
    bool passedOnce = false;
};

class $modify(AutoPassPlayLayer, PlayLayer) {
    struct Fields {
        bool m_holding = false;
        float m_holdTimer = 0.f;
        float m_cooldown = 0.f;
        bool m_recordedDeath = false;
        float m_activeSpotX = -10000.f;
        float m_activeSpotOffset = 0.f;
        bool m_activeSpotTriggered = false;
        std::vector<LearnedSpot> m_spots;
    };

    LearnedSpot* findOrCreateSpot(float x, bool createIfMissing) {
        for (auto& s : m_fields->m_spots) {
            if (std::abs(s.x - x) < 75.f) {
                return &s;
            }
        }
        if (!createIfMissing) return nullptr;
        m_fields->m_spots.push_back(LearnedSpot{x, 0.f, 0, false});
        return &m_fields->m_spots.back();
    }

    void commitActiveSpotIfPassed() {
        if (m_fields->m_activeSpotTriggered && m_fields->m_activeSpotX > -9000.f) {
            auto* spot = findOrCreateSpot(m_fields->m_activeSpotX, true);
            if (spot) {
                spot->offset = m_fields->m_activeSpotOffset;
                spot->passedOnce = true;
            }
        }
        m_fields->m_activeSpotTriggered = false;
        m_fields->m_activeSpotX = -10000.f;
        m_fields->m_activeSpotOffset = 0.f;
    }

    void setBotHold(bool hold) {
        if (m_fields->m_holding == hold) return;
        m_fields->m_holding = hold;
        this->handleButton(hold, 1, true);
    }

    // Dispara um toque curto e permite cliques seguidos sem travar o estado
    void triggerRapidClick(float holdDuration, float cooldownDuration) {
        this->handleButton(false, 1, true);
        this->handleButton(true, 1, true);
        m_fields->m_holding = true;
        m_fields->m_holdTimer = holdDuration;
        m_fields->m_cooldown = cooldownDuration;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        m_fields->m_holding = false;
        m_fields->m_holdTimer = 0.f;
        m_fields->m_cooldown = 0.f;
        m_fields->m_recordedDeath = false;
        m_fields->m_activeSpotTriggered = false;
        m_fields->m_activeSpotX = -10000.f;
        m_fields->m_activeSpotOffset = 0.f;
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
                float deathX = m_fields->m_activeSpotTriggered && m_fields->m_activeSpotX > -9000.f
                    ? m_fields->m_activeSpotX
                    : m_player1->getPositionX();

                auto* spot = findOrCreateSpot(deathX, true);
                if (spot) {
                    spot->fails += 1;
                    spot->passedOnce = false;
                    const float candidates[4] = {-24.f, 18.f, -42.f, 32.f};
                    spot->offset = candidates[spot->fails % 4];
                }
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

        if (m_fields->m_activeSpotTriggered && pPos.x > m_fields->m_activeSpotX + 36.f) {
            commitActiveSpotIfPassed();
        }

        float speedMult = 1.0f;
        if (m_player1->m_playerSpeed > 0.f) {
            speedMult = std::clamp(m_player1->m_playerSpeed, 0.7f, 2.2f);
        }

        float baseLookahead = 105.f * speedMult;

        bool redAhead = false;       // Vermelho = perigo
        bool redBelow = false;
        bool redAbove = false;
        bool blueTowerAhead = false; // Azul = bloco / torre para subir
        bool greenOrbAhead = false;  // Verde = orb

        float nearestRedDx = baseLookahead;
        float nearestRedX = 0.f;
        int blueBlocksInColumn = 0;

        if (m_objects) {
            for (int i = 0; i < m_objects->count(); ++i) {
                auto obj = static_cast<GameObject*>(m_objects->objectAtIndex(i));
                if (!obj || obj->m_isGroupDisabled) continue;

                float objX = obj->getPositionX();
                float dx = objX - pPos.x;
                if (dx < -15.f || dx > baseLookahead + 65.f) continue;

                float dy = obj->getPositionY() - pPos.y;
                HitboxKind kind = classifyObjectHitbox(obj);

                if (kind == HitboxKind::RedDanger) {
                    float spotOffset = 0.f;
                    if (auto* known = findOrCreateSpot(objX, false)) {
                        spotOffset = known->offset;
                    }
                    float effLookahead = std::clamp(baseLookahead + spotOffset, 55.f, 220.f);

                    if (dx > 0.f && dx < effLookahead && std::abs(dy) < 48.f) {
                        if (!redAhead || dx < nearestRedDx) {
                            redAhead = true;
                            nearestRedDx = dx;
                            nearestRedX = objX;
                        }
                    }
                    if (dy < 0.f && dy > -75.f && dx > -10.f && dx < 95.f * speedMult) {
                        redBelow = true;
                    }
                    if (dy > 0.f && dy < 75.f && dx > -10.f && dx < 95.f * speedMult) {
                        redAbove = true;
                    }
                } else if (kind == HitboxKind::BlueBlock) {
                    // Detecta blocos solidos (torres/escadas) logo a frente acima do pe do player
                    if (dx > -6.f && dx < 72.f * speedMult && dy > -12.f && dy < 140.f) {
                        ++blueBlocksInColumn;
                    }
                } else if (kind == HitboxKind::GreenOrb) {
                    if (dx > -8.f && dx < 62.f * speedMult && std::abs(dy) < 52.f) {
                        greenOrbAhead = true;
                    }
                }
            }
        }

        if (blueBlocksInColumn >= 1) {
            blueTowerAhead = true;
        }

        float activeOffset = 0.f;
        if (redAhead) {
            if (auto* known = findOrCreateSpot(nearestRedX, false)) {
                activeOffset = known->offset;
            }
        }

        if (m_player1->m_isShip || m_player1->m_isBird) {
            if (redAbove && !redBelow) {
                setBotHold(false);
            } else if (redBelow || blueTowerAhead || (pPos.y < 135.f && !redAbove)) {
                triggerRapidClick(0.055f, 0.045f);
                if (redBelow) {
                    m_fields->m_activeSpotTriggered = true;
                    m_fields->m_activeSpotX = pPos.x;
                    m_fields->m_activeSpotOffset = activeOffset;
                }
            } else if (pPos.y > 255.f) {
                setBotHold(false);
            }
        } else if (m_player1->m_isDart) {
            if (redAbove && !redBelow) {
                setBotHold(false);
            } else if (redBelow || (pPos.y < 135.f && !redAbove)) {
                triggerRapidClick(0.045f, 0.035f);
            } else if (pPos.y > 245.f) {
                setBotHold(false);
            }
        } else if (m_player1->m_isSwing) {
            if ((redAhead || redBelow || blueTowerAhead) && m_fields->m_cooldown <= 0.f) {
                triggerRapidClick(0.045f, 0.07f);
                m_fields->m_activeSpotTriggered = true;
                m_fields->m_activeSpotX = nearestRedX > 0.f ? nearestRedX : pPos.x;
                m_fields->m_activeSpotOffset = activeOffset;
            }
        } else {
            // Cube, Ball, Robot, Spider:
            // Verde (Orb): aciona clique rapido mesmo no ar
            if (greenOrbAhead && m_fields->m_cooldown <= 0.f) {
                triggerRapidClick(0.05f, 0.05f);
            }
            // Azul (Torre/Bloco) ou Vermelho (Perigo): cliques seguidos curtos para escalar torres e desviar
            else if ((blueTowerAhead || redAhead) && (m_player1->m_isOnGround || blueTowerAhead) && m_fields->m_cooldown <= 0.f) {
                float effLookahead = std::clamp(baseLookahead + activeOffset, 55.f, 220.f);
                float distRatio = std::clamp(nearestRedDx / std::max(effLookahead, 1.f), 0.2f, 1.0f);
                float baseHold = m_player1->m_isRobot
                    ? (0.09f + 0.07f * distRatio)
                    : (0.035f + 0.035f * distRatio);
                // Cooldown curto permite cliques seguidos em torres e sequencias
                float nextCooldown = blueTowerAhead ? 0.045f : 0.075f;

                triggerRapidClick(baseHold, nextCooldown);

                if (redAhead) {
                    m_fields->m_activeSpotTriggered = true;
                    m_fields->m_activeSpotX = nearestRedX;
                    m_fields->m_activeSpotOffset = activeOffset;
                }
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
