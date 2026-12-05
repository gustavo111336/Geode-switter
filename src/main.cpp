#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/ui/Popup.hpp>

using namespace geode::prelude;

// Janela (Popup) com todas as opcoes
class SwitcherPopup : public geode::Popup {
protected:
    bool setup() {
        this->setTitle("Gamemode Switcher");

        auto winSize = m_mainLayer->getContentSize();

        // --- 1. GAMEMODES ---
        auto gmLabel = CCLabelBMFont::create("Gamemode:", "goldFont.fnt");
        gmLabel->setScale(0.55f);
        gmLabel->setPosition({winSize.width / 2, winSize.height - 48.f});
        m_mainLayer->addChild(gmLabel);

        auto gmMenu = CCMenu::create();
        gmMenu->setPosition({winSize.width / 2, winSize.height - 75.f});
        gmMenu->setContentSize({winSize.width - 30.f, 35.f});
        gmMenu->setLayout(RowLayout::create()->setGap(4.f)->setAutoScale(true));

        struct GMOption { const char* name; int id; };
        std::vector<GMOption> gamemodes = {
            {"Cube", 0}, {"Ship", 1}, {"Ball", 2}, {"UFO", 3},
            {"Wave", 4}, {"Robot", 5}, {"Spider", 6}, {"Swing", 7}
        };

        for (auto& gm : gamemodes) {
            auto spr = ButtonSprite::create(gm.name, "goldFont.fnt", "GJ_button_01.png", 0.7f);
            spr->setScale(0.55f);
            auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(SwitcherPopup::onSelectGamemode));
            btn->setTag(gm.id);
            gmMenu->addChild(btn);
        }
        gmMenu->updateLayout();
        m_mainLayer->addChild(gmMenu);

        // --- 2. MODO (CLASSICO vs PLATAFORMA) ---
        auto modeMenu = CCMenu::create();
        modeMenu->setPosition({winSize.width / 2, winSize.height - 118.f});
        modeMenu->setContentSize({winSize.width - 40.f, 30.f});
        modeMenu->setLayout(RowLayout::create()->setGap(10.f));

        auto classicSpr = ButtonSprite::create("Classico", "goldFont.fnt", "GJ_button_04.png", 0.7f);
        classicSpr->setScale(0.6f);
        auto classicBtn = CCMenuItemSpriteExtra::create(classicSpr, this, menu_selector(SwitcherPopup::onSelectMode));
        classicBtn->setTag(0); // false = classico

        auto platSpr = ButtonSprite::create("Plataforma", "goldFont.fnt", "GJ_button_04.png", 0.7f);
        platSpr->setScale(0.6f);
        auto platBtn = CCMenuItemSpriteExtra::create(platSpr, this, menu_selector(SwitcherPopup::onSelectMode));
        platBtn->setTag(1); // true = plataforma

        modeMenu->addChild(classicBtn);
        modeMenu->addChild(platBtn);
        modeMenu->updateLayout();
        m_mainLayer->addChild(modeMenu);

        // --- 3. GRAVIDADE (DE PE vs DEITADA) ---
        auto gravMenu = CCMenu::create();
        gravMenu->setPosition({winSize.width / 2, winSize.height - 155.f});
        gravMenu->setContentSize({winSize.width - 40.f, 30.f});
        gravMenu->setLayout(RowLayout::create()->setGap(10.f));

        auto upSpr = ButtonSprite::create("Gravidade: De Pe", "goldFont.fnt", "GJ_button_02.png", 0.7f);
        upSpr->setScale(0.58f);
        auto upBtn = CCMenuItemSpriteExtra::create(upSpr, this, menu_selector(SwitcherPopup::onSelectGravity));
        upBtn->setTag(0); // normal

        auto downSpr = ButtonSprite::create("Gravidade: Deitada", "goldFont.fnt", "GJ_button_02.png", 0.7f);
        downSpr->setScale(0.58f);
        auto downBtn = CCMenuItemSpriteExtra::create(downSpr, this, menu_selector(SwitcherPopup::onSelectGravity));
        downBtn->setTag(1); // invertida

        gravMenu->addChild(upBtn);
        gravMenu->addChild(downBtn);
        gravMenu->updateLayout();
        m_mainLayer->addChild(gravMenu);

        // --- 4. VELOCIDADE ---
        auto speedLabel = CCLabelBMFont::create("Velocidade:", "goldFont.fnt");
        speedLabel->setScale(0.55f);
        speedLabel->setPosition({winSize.width / 2, winSize.height - 188.f});
        m_mainLayer->addChild(speedLabel);

        auto speedMenu = CCMenu::create();
        speedMenu->setPosition({winSize.width / 2, winSize.height - 215.f});
        speedMenu->setContentSize({winSize.width - 30.f, 30.f});
        speedMenu->setLayout(RowLayout::create()->setGap(6.f));

        struct SpeedOption { const char* label; int tag; };
        std::vector<SpeedOption> speeds = {
            {"0.5x", 0}, {"1x", 1}, {"2x", 2}, {"3x", 3}, {"4x", 4}
        };

        for (auto& sp : speeds) {
            auto spr = ButtonSprite::create(sp.label, "goldFont.fnt", "GJ_button_05.png", 0.7f);
            spr->setScale(0.6f);
            auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(SwitcherPopup::onSelectSpeed));
            btn->setTag(sp.tag);
            speedMenu->addChild(btn);
        }
        speedMenu->updateLayout();
        m_mainLayer->addChild(speedMenu);

        auto extraMenu = CCMenu::create();
        extraMenu->setPosition({winSize.width / 2, 28.f});
        extraMenu->setContentSize({winSize.width - 30.f, 28.f});
        extraMenu->setLayout(RowLayout::create()->setGap(6.f)->setAutoScale(true));

        auto normSpr = ButtonSprite::create("Normal", "goldFont.fnt", "GJ_button_01.png", 0.7f);
        normSpr->setScale(0.55f);
        auto normBtn = CCMenuItemSpriteExtra::create(normSpr, this, menu_selector(SwitcherPopup::onSelectMini));
        normBtn->setTag(0);

        auto miniSpr = ButtonSprite::create("Pequeno", "goldFont.fnt", "GJ_button_01.png", 0.7f);
        miniSpr->setScale(0.55f);
        auto miniBtn = CCMenuItemSpriteExtra::create(miniSpr, this, menu_selector(SwitcherPopup::onSelectMini));
        miniBtn->setTag(1);

        auto freeSpr = ButtonSprite::create("Free Mode", "goldFont.fnt", "GJ_button_04.png", 0.7f);
        freeSpr->setScale(0.55f);
        auto freeBtn = CCMenuItemSpriteExtra::create(freeSpr, this, menu_selector(SwitcherPopup::onSelectFreeMode));

        auto wavePlatSpr = ButtonSprite::create("Wave+Plat", "goldFont.fnt", "GJ_button_02.png", 0.7f);
        wavePlatSpr->setScale(0.55f);
        auto wavePlatBtn = CCMenuItemSpriteExtra::create(wavePlatSpr, this, menu_selector(SwitcherPopup::onSelectWavePlatformer));

        extraMenu->addChild(normBtn);
        extraMenu->addChild(miniBtn);
        extraMenu->addChild(freeBtn);
        extraMenu->addChild(wavePlatBtn);
        extraMenu->updateLayout();
        m_mainLayer->addChild(extraMenu);

        return true;
    }

    // Aplica o Gamemode no Player 1 (e Player 2 se tiver dual)
    void applyGamemodeToPlayer(PlayerObject* p, int id) {
        if (!p) return;
        p->toggleFlyMode(false, false);
        p->toggleRollMode(false, false);
        p->toggleBirdMode(false, false);
        p->toggleDartMode(false, false);
        p->toggleRobotMode(false, false);
        p->toggleSpiderMode(false, false);
        p->toggleSwingMode(false, false);

        p->m_yVelocity = 0.0;
        switch (id) {
            case 1: p->toggleFlyMode(true, false); break;
            case 2: p->toggleRollMode(true, false); break;
            case 3: p->toggleBirdMode(true, false); break;
            case 4: p->toggleDartMode(true, false); break;
            case 5: p->toggleRobotMode(true, false); break;
            case 6: p->toggleSpiderMode(true, false); break;
            case 7: p->toggleSwingMode(true, false); break;
            default: break; // 0 = Cube
        }
    }

    void onSelectGamemode(CCObject* sender) {
        auto pl = PlayLayer::get();
        if (!pl) return;
        int id = sender->getTag();
        applyGamemodeToPlayer(pl->m_player1, id);
        if (pl->m_gameState.m_isDualMode) {
            applyGamemodeToPlayer(pl->m_player2, id);
        }
        Notification::create("Gamemode alterado!", NotificationIcon::Success, 0.8f)->show();
    }


    void setPlatformerState(PlayLayer* pl, bool enable) {
        if (!pl) return;
        pl->m_isPlatformer = enable;
        if (pl->m_levelSettings) {
            pl->m_levelSettings->m_platformerMode = enable;
        }
        if (pl->m_player1) {
            pl->m_player1->togglePlatformerMode(enable);
            pl->m_player1->m_platformerXVelocity = 0.0;
            pl->m_player1->m_yVelocity = 0.0;
            pl->m_player1->m_isOnGround = false;
        }
        if (pl->m_player2) {
            pl->m_player2->togglePlatformerMode(enable);
            pl->m_player2->m_platformerXVelocity = 0.0;
            pl->m_player2->m_yVelocity = 0.0;
            pl->m_player2->m_isOnGround = false;
        }
        // Tenta tornar visiveis os botoes de plataforma caso existam na UI do PlayLayer
        if (auto ui = pl->m_uiLayer) {
            for (int i = 0; i < ui->getChildrenCount(); ++i) {
                if (auto child = static_cast<CCNode*>(ui->getChildren()->objectAtIndex(i))) {
                    child->setVisible(true);
                }
            }
        }
    }

    void onSelectMini(CCObject* sender) {
        auto pl = PlayLayer::get();
        if (!pl || !pl->m_player1) return;
        bool isMini = (sender->getTag() == 1);
        pl->m_player1->togglePlayerScale(isMini, false);
        if (pl->m_player2) pl->m_player2->togglePlayerScale(isMini, false);
        Notification::create(isMini ? "Modo Pequeno!" : "Modo Normal!", NotificationIcon::Info, 0.8f)->show();
    }

    void onSelectFreeMode(CCObject*) {
        auto pl = PlayLayer::get();
        if (!pl || !pl->m_player1) return;
        pl->m_player1->m_yVelocity = 0.0;
        pl->m_player1->m_isOnGround = false;
        if (pl->m_player2) {
            pl->m_player2->m_yVelocity = 0.0;
            pl->m_player2->m_isOnGround = false;
        }
        Notification::create("Free Mode ativado!", NotificationIcon::Success, 0.8f)->show();
    }

    void onSelectWavePlatformer(CCObject*) {
        auto pl = PlayLayer::get();
        if (!pl || !pl->m_player1) return;
        setPlatformerState(pl, true);
        applyGamemodeToPlayer(pl->m_player1, 4); // 4 = Wave / Dart
        if (pl->m_gameState.m_isDualMode && pl->m_player2) {
            applyGamemodeToPlayer(pl->m_player2, 4);
        }
        Notification::create("Wave + Plataforma!", NotificationIcon::Success, 0.8f)->show();
    }

    void onSelectMode(CCObject* sender) {
        auto pl = PlayLayer::get();
        if (!pl || !pl->m_player1) return;
        bool isPlat = (sender->getTag() == 1);
        setPlatformerState(pl, isPlat);
        Notification::create(isPlat ? "Modo Plataforma!" : "Modo Classico!", NotificationIcon::Info, 0.8f)->show();
    }

    void onSelectGravity(CCObject* sender) {
        auto pl = PlayLayer::get();
        if (!pl || !pl->m_player1) return;
        bool upsideDown = (sender->getTag() == 1);
        pl->m_player1->flipGravity(upsideDown, true);
        if (pl->m_player2) pl->m_player2->flipGravity(upsideDown, true);
        Notification::create(upsideDown ? "Gravidade Deitada!" : "Gravidade De Pe!", NotificationIcon::Info, 0.8f)->show();
    }

    void onSelectSpeed(CCObject* sender) {
        auto pl = PlayLayer::get();
        if (!pl || !pl->m_player1) return;
        float speedValues[] = {0.7f, 0.9f, 1.1f, 1.3f, 1.6f};
        int idx = sender->getTag();
        if (idx >= 0 && idx < 5) {
            pl->m_player1->updateTimeMod(speedValues[idx], false);
            if (pl->m_player2) pl->m_player2->updateTimeMod(speedValues[idx], false);
            Notification::create("Velocidade alterada!", NotificationIcon::Success, 0.8f)->show();
        }
    }

public:
    static SwitcherPopup* create() {
        auto ret = new SwitcherPopup();
        if (ret && ret->init(380.f, 250.f)) {
            ret->setup();
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

// Adiciona o botao no PauseLayer
class $modify(MyPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto spr = CCSprite::createWithSpriteFrameName("GJ_updateBtn_001.png");
        if (!spr) {
            spr = CCSprite::createWithSpriteFrameName("GJ_plusBtn_001.png");
        }
        if (!spr) {
            spr = CCSprite::create("GJ_button_01.png");
        }
        if (!spr) {
            return;
        }
        spr->setScale(0.75f);

        auto btn = CCMenuItemSpriteExtra::create(
            spr,
            this,
            menu_selector(MyPauseLayer::onOpenSwitcher)
        );
        if (!btn) {
            return;
        }
        btn->setID("gamemode-switcher-btn"_spr);

        if (auto leftMenu = this->getChildByID("left-button-menu")) {
            leftMenu->addChild(btn);
            leftMenu->updateLayout();
            return;
        }
        if (auto rightMenu = this->getChildByID("right-button-menu")) {
            rightMenu->addChild(btn);
            rightMenu->updateLayout();
            return;
        }

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto menu = CCMenu::create();
        menu->setID("gamemode-switcher-menu"_spr);
        menu->setPosition({winSize.width - 55.f, winSize.height * 0.5f + 60.f});
        menu->setZOrder(50);
        btn->setPosition({0.f, 0.f});
        menu->addChild(btn);
        this->addChild(menu);
    }

    void onOpenSwitcher(CCObject*) {
        if (auto popup = SwitcherPopup::create()) {
            popup->show();
        }
    }
};
