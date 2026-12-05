#include <Geode/Geode.hpp>
using namespace geode::prelude;

#include <Geode/binding/GameLevelManager.hpp>
#include <Geode/binding/LevelInfoLayer.hpp>
#include <Geode/binding/FMODAudioEngine.hpp>
#include <Geode/modify/CreatorLayer.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/utils/web.hpp>
#include "levels.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <set>
#include <string>

static bool c_custom = false;
static bool g_viewCustomMap = false;
static std::vector<std::string> c_customBG;
static std::vector<std::string> g_customBGM;

static std::string getCustomMapPath() {
    auto configDir = Mod::get()->getConfigDir(true);
    auto customDir = configDir / "custom";
    (void)geode::utils::file::createDirectoryAll(customDir);
    return (customDir / "map.json").string();
}

static std::vector<World> customTM(float width, float height) {
    if (!g_viewCustomMap) {
        c_custom = false;
        c_customBG.clear();
        g_customBGM.clear();
        return getWorlds(width, height);
    }
    auto mapPath = getCustomMapPath();

    auto gg = geode::utils::file::readString(mapPath);
    if (!gg) {
        c_custom = false;
        c_customBG.clear();
        g_customBGM.clear();
        return getWorlds(width, height);
    }

    auto yayyyy = matjson::parse(*gg);
    if (!yayyyy || !yayyyy.unwrap().isArray()) {
        c_custom = false;
        c_customBG.clear();
        g_customBGM.clear();
        return getWorlds(width, height);
    }

    std::vector<World> worlds;
    c_customBG.clear();
    g_customBGM.clear();

    for (auto& wv : yayyyy.unwrap()) {
        World w;
        w.title = wv["title"].asString().unwrapOr("");
        w.desc  = wv["shortText"].asString().unwrapOr("");
        std::string bg = wv["background"].asString().unwrapOr("");
        std::string music = wv["music"].asString().unwrapOr("");
        w.audio = "";

        if (wv["levels"].isArray()) {
            for (auto& lv : wv["levels"]) {
                WorldLevel l;
                double rawx = lv["x"].asDouble().unwrapOr(0.0);
                double rawy = lv["y"].asDouble().unwrapOr(0.0);
                l.x = (rawx > 0 && rawx <= 1) ? float(rawx * width) : float(rawx);
                l.y = (rawy > 0 && rawy <= 1) ? float(rawy * height) : float(rawy);
                l.levelID = lv["levelID"].asInt().unwrapOr(0);
                l.order = lv["order"].asInt().unwrapOr(0);
                l.authorName = lv["authorName"].asString().unwrapOr("");
                l.accountID = lv["accountID"].asInt().unwrapOr(0);
                l.userID = lv["userID"].asInt().unwrapOr(0);
                w.levels.push_back(l);
            }
        }

        worlds.push_back(w);
        c_customBG.push_back(bg);
        g_customBGM.push_back(music);
    }

    if (worlds.empty()) {
        c_custom = false;
        return getWorlds(width, height);
    }

    c_custom = true;
    return worlds;
}

static void saveWorldsToCustomJson(const std::vector<World>& worlds) {
    auto arr = matjson::Value::array();
    for (size_t wi = 0; wi < worlds.size(); ++wi) {
        const auto& w = worlds[wi];
        auto lvArr = matjson::Value::array();
        for (const auto& l : w.levels) {
            auto lvObj = matjson::makeObject({
                {"x", static_cast<double>(l.x)},
                {"y", static_cast<double>(l.y)},
                {"levelID", l.levelID},
                {"order", l.order},
                {"authorName", l.authorName},
                {"accountID", l.accountID},
                {"userID", l.userID}
            });
            lvArr.push(lvObj);
        }

        std::string bg = (wi < c_customBG.size()) ? c_customBG[wi] : "";
        std::string music = (wi < g_customBGM.size()) ? g_customBGM[wi] : "";

        auto wObj = matjson::makeObject({
            {"title", w.title},
            {"shortText", w.desc},
            {"background", bg},
            {"music", music},
            {"levels", lvArr}
        });
        arr.push(wObj);
    }

    (void)geode::utils::file::writeString(getCustomMapPath(), arr.dump());
}

class WorldLvl : public LevelDownloadDelegate {
public:
    WorldLevel wlvl;
    void levelDownloadFinished(GJGameLevel* level) override {
        GameLevelManager::get()->m_levelDownloadDelegate = nullptr;
        level->m_creatorName = wlvl.authorName;
        level->m_accountID = wlvl.accountID;
        level->m_userID = wlvl.userID;
        auto scene = LevelInfoLayer::scene(level, false);
        scene->setUserObject("is-world-level"_spr, CCBool::create(true));
        CCDirector::sharedDirector()->pushScene(CCTransitionFade::create(0.5f, scene));
    }
    void levelDownloadFailed(int id) override {
        FLAlertLayer::create(
            "Download Failed",
            "Failed to download the level. Please try again later.",
            "OK"
        )->show();
        GameLevelManager::get()->m_levelDownloadDelegate = nullptr;
    }
};
static inline WorldLvl s_delegate;

class WorldsLayer;

class LevelIdInputPopup : public geode::Popup {
public:
    static LevelIdInputPopup* create(
        WorldsLayer* owner,
        bool editExisting,
        int targetIndex,
        int initialLevelId,
        std::function<void(int newLevelId)> onConfirm
    ) {
        auto ret = new LevelIdInputPopup();
        if (ret->initPopup(owner, editExisting, targetIndex, initialLevelId, std::move(onConfirm))) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

protected:
    WorldsLayer* m_owner = nullptr;
    bool m_editExisting = false;
    int m_targetIndex = 0;
    TextInput* m_input = nullptr;
    std::function<void(int)> m_onConfirm;

    bool initPopup(
        WorldsLayer* owner,
        bool editExisting,
        int targetIndex,
        int initialLevelId,
        std::function<void(int)> onConfirm
    ) {
        if (!Popup::init(280.f, 165.f)) return false;

        m_owner = owner;
        m_editExisting = editExisting;
        m_targetIndex = targetIndex;
        m_onConfirm = std::move(onConfirm);

        this->setTitle(editExisting ? "Editar o level" : "Botar ID do level");

        auto winSize = m_mainLayer->getContentSize();

        auto label = CCLabelBMFont::create(
            editExisting ? "Novo ID para o level:" : "ID do novo level:",
            "bigFont.fnt"
        );
        label->setScale(0.42f);
        label->setPosition({winSize.width / 2.f, winSize.height * 0.66f});
        m_mainLayer->addChild(label);

        m_input = TextInput::create(180.f, "Ex: 123562726");
        m_input->setCommonFilter(CommonFilter::Int);
        m_input->setPosition({winSize.width / 2.f, winSize.height * 0.45f});
        if (initialLevelId > 0) {
            m_input->setString(std::to_string(initialLevelId));
        }
        m_mainLayer->addChild(m_input);

        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        m_mainLayer->addChild(menu);

        auto okSpr = ButtonSprite::create("Salvar", "goldFont.fnt", "GJ_button_01.png", 0.7f);
        okSpr->setScale(0.75f);
        auto okBtn = CCMenuItemSpriteExtra::create(okSpr, this, menu_selector(LevelIdInputPopup::onSave));
        okBtn->setPosition({winSize.width / 2.f, winSize.height * 0.20f});
        menu->addChild(okBtn);

        return true;
    }

    void onSave(CCObject*) {
        if (!m_input) return;
        std::string raw = m_input->getString();
        int lvlId = std::atoi(raw.c_str());
        if (lvlId <= 0) {
            Notification::create("Digite um ID valido!", NotificationIcon::Warning, 1.2f)->show();
            return;
        }
        if (m_onConfirm) {
            m_onConfirm(lvlId);
        }
        this->onClose(nullptr);
    }
};

class WorldsLayer : public cocos2d::CCLayer {
public:
    CREATE_FUNC(WorldsLayer);

    size_t theWorldWeAreIn = 0;
    CCMenuItemSpriteExtra* prevBtn = nullptr;
    CCMenuItemSpriteExtra* nextBtn = nullptr;
    std::string bgmAudio;

    bool init() override {
        if (!CCLayer::init()) return false;
        auto win = CCDirector::sharedDirector()->getWinSize();

        auto menu = CCMenu::create();
        menu->setID("world-menu");
        menu->setPosition({0, 0});
        addChild(menu);

        auto discordSpr = CCSprite::createWithSpriteFrameName("gj_discordIcon_001.png");
        auto discordBtn = CCMenuItemSpriteExtra::create(discordSpr, this, menu_selector(WorldsLayer::onDiscord));
        discordBtn->setID("discord-btn");
        discordBtn->setPosition({
            win.width - discordSpr->getContentSize().width / 2 - 13.f,
            discordSpr->getContentSize().height / 2 + 20.f
        });
        menu->addChild(discordBtn);

        auto title = CCLabelBMFont::create("", "bigFont.fnt");
        title->setID("world-name");
        title->setPosition(win.width / 2, win.height - 25.f);
        title->setScale(0.6f);
        this->addChild(title);

        // Setinha em cima para acessar o seu mapa customizado
        auto topArrowSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_03_001.png");
        if (!topArrowSpr) {
            topArrowSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
        }
        if (topArrowSpr) {
            topArrowSpr->setRotation(90.f);
            topArrowSpr->setScale(0.75f);
            auto topArrowBtn = CCMenuItemSpriteExtra::create(
                topArrowSpr,
                this,
                menu_selector(WorldsLayer::onOpenMyCustomMap)
            );
            topArrowBtn->setID("my-custom-map-arrow");
            topArrowBtn->setPosition({win.width - 36.f, win.height - 26.f});
            menu->addChild(topArrowBtn);
        }

        auto funnytext = CCLabelBMFont::create("", "bigFont.fnt");
        funnytext->setID("funny-text");
        funnytext->setPosition(win.width / 2, win.height / 1.15f);
        funnytext->setScale(0.4f);
        this->addChild(funnytext);

        auto backSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
        auto backBtn = CCMenuItemSpriteExtra::create(backSpr, this, menu_selector(WorldsLayer::onBack));
        backBtn->setPosition({30.f, win.height - 30.f});
        backBtn->setID("back-btn");
        menu->addChild(backBtn);

        auto prevSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_03_001.png");
        prevBtn = CCMenuItemSpriteExtra::create(prevSpr, this, menu_selector(WorldsLayer::onMINUSWORLD));
        prevBtn->setPosition({50.f, win.height / 2});
        prevBtn->setID("prev-btn");
        menu->addChild(prevBtn);

        auto nextSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_03_001.png");
        nextSpr->setFlipX(true);
        nextBtn = CCMenuItemSpriteExtra::create(nextSpr, this, menu_selector(WorldsLayer::onPLUSWORLD));
        nextBtn->setPosition({win.width - 50.f, win.height / 2});
        nextBtn->setID("next-btn");
        menu->addChild(nextBtn);

        auto customMaps = CCSprite::createWithSpriteFrameName("GJ_chatBtn_01_001.png");
        auto customMapBtn = CCMenuItemSpriteExtra::create(customMaps, this, menu_selector(WorldsLayer::onCM));
        customMapBtn->setPosition({20.f, win.height / 12});
        customMapBtn->setID("custom-btn");
        menu->addChild(customMapBtn);

        // Simbolo de "+" embaixo para editar o level ou adicionar outro level por ID
        auto plusSpr = CCSprite::createWithSpriteFrameName("GJ_plusBtn_001.png");
        if (!plusSpr) {
            plusSpr = CCSprite::createWithSpriteFrameName("GJ_plus2Btn_001.png");
        }
        if (plusSpr) {
            plusSpr->setScale(0.85f);
            auto addBtn = CCMenuItemSpriteExtra::create(plusSpr, this, menu_selector(WorldsLayer::onPlusMenu));
            addBtn->setID("add-level-btn");
            addBtn->setPosition({win.width / 2.f, 26.f});
            menu->addChild(addBtn);
        }

        this->refreshLvls(0);
        this->schedule(schedule_selector(WorldsLayer::refreshLvls), 2.5f);

        return true;
    }

    std::vector<World> ensureCustomMapExists() {
        auto win = CCDirector::sharedDirector()->getWinSize();
        g_viewCustomMap = true;
        auto worlds = customTM(win.width, win.height);
        if (c_custom && !worlds.empty()) {
            return worlds;
        }

        World baseWorld;
        baseWorld.title = "Meu Mapa Customizado";
        baseWorld.desc = "Clique no + embaixo para editar ou por IDs";
        baseWorld.audio = "";
        baseWorld.levels.push_back(WorldLevel{
            123562726,
            win.width * 0.50f,
            win.height * 0.50f,
            1,
            "Custom",
            0,
            0
        });

        std::vector<World> created = {baseWorld};
        c_customBG = {""};
        g_customBGM = {""};
        saveWorldsToCustomJson(created);
        c_custom = true;
        return created;
    }

    void onOpenMyCustomMap(CCObject*) {
        if (!g_viewCustomMap) {
            ensureCustomMapExists();
            theWorldWeAreIn = 0;
            this->refreshLvls(0);
            Notification::create("Meu Mapa Customizado!", NotificationIcon::Success, 1.2f)->show();
        } else {
            g_viewCustomMap = false;
            c_custom = false;
            theWorldWeAreIn = 0;
            this->refreshLvls(0);
            Notification::create("Mundos Normais!", NotificationIcon::Info, 1.2f)->show();
        }
    }

    void onPlusMenu(CCObject*) {
        geode::createQuickPopup(
            "Customizar Levels",
            "Escolha uma opcao para o mapa:",
            "Editar o level",
            "Botar ID outro level",
            [this](auto, bool editBtn) {
                auto win = CCDirector::sharedDirector()->getWinSize();
                auto worlds = ensureCustomMapExists();
                size_t wIdx = std::min(theWorldWeAreIn, worlds.size() - 1);
                auto& w = worlds[wIdx];

                if (editBtn) {
                    int targetIdx = w.levels.empty() ? 0 : static_cast<int>(w.levels.size() - 1);
                    int currentId = w.levels.empty() ? 123562726 : w.levels[targetIdx].levelID;

                    LevelIdInputPopup::create(
                        this,
                        true,
                        targetIdx,
                        currentId,
                        [this, wIdx, targetIdx](int newId) mutable {
                            auto ws = ensureCustomMapExists();
                            if (wIdx >= ws.size()) wIdx = 0;
                            if (ws[wIdx].levels.empty()) {
                                auto win2 = CCDirector::sharedDirector()->getWinSize();
                                ws[wIdx].levels.push_back(WorldLevel{
                                    newId, win2.width * 0.5f, win2.height * 0.5f, 1, "Player", 0, 0
                                });
                            } else {
                                int idx = std::clamp(targetIdx, 0, static_cast<int>(ws[wIdx].levels.size() - 1));
                                ws[wIdx].levels[idx].levelID = newId;
                            }
                            saveWorldsToCustomJson(ws);
                            theWorldWeAreIn = wIdx;
                            this->refreshLvls(0);
                            Notification::create(fmt::format("Level atualizado para ID {}!", newId), NotificationIcon::Success, 1.2f)->show();
                        }
                    )->show();
                } else {
                    LevelIdInputPopup::create(
                        this,
                        false,
                        -1,
                        0,
                        [this, wIdx](int addedId) mutable {
                            auto ws = ensureCustomMapExists();
                            if (wIdx >= ws.size()) wIdx = 0;
                            auto win2 = CCDirector::sharedDirector()->getWinSize();
                            int nextOrder = static_cast<int>(ws[wIdx].levels.size()) + 1;
                            float t = static_cast<float>(nextOrder) / 12.f;
                            float nx = win2.width * (0.20f + 0.60f * ((nextOrder * 0.37f) - std::floor(nextOrder * 0.37f)));
                            float ny = win2.height * (0.25f + 0.55f * (0.5f + 0.4f * std::sin(t * 6.2831f)));

                            ws[wIdx].levels.push_back(WorldLevel{
                                addedId,
                                nx,
                                ny,
                                nextOrder,
                                "Custom",
                                0,
                                0
                            });
                            saveWorldsToCustomJson(ws);
                            theWorldWeAreIn = wIdx;
                            this->refreshLvls(0);
                            Notification::create(fmt::format("Level ID {} adicionado!", addedId), NotificationIcon::Success, 1.2f)->show();
                        }
                    )->show();
                }
            }
        );
    }

    void refreshLvls(float) {
        auto win = CCDirector::sharedDirector()->getWinSize();
        auto menu = static_cast<CCMenu*>(this->getChildByID("world-menu"));
        if (!menu) return;
        auto children = menu->getChildren();
        if (children && children->count()) {
            for (int i = children->count() - 1; i >= 0; --i) {
                auto btn = static_cast<CCNode*>(children->objectAtIndex(i));
                std::string id = btn->getID();
                if (id.rfind("lvl-", 0) == 0) {
                    menu->removeChild(btn, true);
                }
            }
        }

        auto worlds = customTM(win.width, win.height);
        if (worlds.empty()) return;

        if (theWorldWeAreIn >= worlds.size()) theWorldWeAreIn = worlds.size() - 1;
        const auto& world = worlds[theWorldWeAreIn];

        std::string naruto;
        if (c_custom && theWorldWeAreIn < c_customBG.size() && !c_customBG[theWorldWeAreIn].empty()) {
            naruto = (geode::Mod::get()->getConfigDir(true) / "custom" / "backgrounds" / c_customBG[theWorldWeAreIn]).string();
        }

        CCSprite* newBg = nullptr;
        if (!naruto.empty()) {
            newBg = CCSprite::create(naruto.c_str());
        }

        if (!newBg) {
            std::string awesome = fmt::format("{}/World{}.png", Mod::get()->getID(), theWorldWeAreIn + 1);
            newBg = CCSprite::create(awesome.c_str());
        }

        if (newBg) {
            newBg->setID("world-bg");
            newBg->setAnchorPoint({0.5f, 0.5f});
            newBg->setPosition({win.width / 2, win.height / 2});

            float scaleX = 1.0f;
            float scaleY = 1.0f;
            if (newBg->getContentSize().width > 0 && newBg->getContentSize().height > 0) {
                scaleX = win.width / newBg->getContentSize().width;
                scaleY = win.height / newBg->getContentSize().height;
            }
            newBg->setScaleX(scaleX);
            newBg->setScaleY(scaleY);

            if (auto old = static_cast<CCSprite*>(this->getChildByID("world-bg"))) {
                if (old != newBg) old->removeFromParentAndCleanup(true);
            }
            this->addChild(newBg, -1);
        }

        if (auto lbl = static_cast<CCLabelBMFont*>(this->getChildByID("world-name"))) {
            lbl->setString(world.title.c_str());
        }
        if (auto lbl = static_cast<CCLabelBMFont*>(this->getChildByID("funny-text"))) {
            lbl->setString(world.desc.c_str());
        }

        std::string epicSounds;
        if (c_custom && theWorldWeAreIn < g_customBGM.size() && !g_customBGM[theWorldWeAreIn].empty()) {
            epicSounds = (geode::Mod::get()->getConfigDir(true) / "custom" / "music" / g_customBGM[theWorldWeAreIn]).string();
        } else {
            epicSounds = world.audio;
        }

        if (!epicSounds.empty() && bgmAudio != epicSounds) {
            bgmAudio = epicSounds;
            FMODAudioEngine::sharedEngine()->playMusic(epicSounds.c_str(), true, 1.0f, 0);
        }

        std::vector<WorldLevel> lvls;
        if (c_custom) {
            lvls = world.levels;
        } else {
            lvls = getWorldLevels(win.width, win.height, static_cast<int>(theWorldWeAreIn + 1));
        }

        cocos2d::CCArray* arr = GameLevelManager::get()->getCompletedLevels(false);
        std::set<int> completed;
        if (arr) {
            for (unsigned i = 0; i < arr->count(); ++i) {
                if (auto g = typeinfo_cast<GJGameLevel*>(arr->objectAtIndex(i))) {
                    completed.insert(g->m_levelID);
                }
            }
        }

        bool unlockAll = geode::Mod::get()->getSettingValue<bool>("unlock-all");
        bool uhh = false;
        for (size_t i = 0; i < lvls.size(); ++i) {
            const auto& e = lvls[i];
            bool unlocked = unlockAll ||
                (e.order == 1) ||
                (lvls.size() >= static_cast<size_t>(e.order) && e.order >= 2 && completed.count(lvls[e.order - 2].levelID) > 0);

            if (!unlocked) { uhh = true; }
            if (uhh && !unlockAll) { continue; }

            std::string frame = unlocked
                ? fmt::format("{}/worldLevelBtn_001.png", Mod::get()->getID())
                : fmt::format("{}/worldLevelBtn_locked_001.png", Mod::get()->getID());

            auto spr = CCSprite::createWithSpriteFrameName(frame.c_str());
            if (!spr) continue;
            if (i == lvls.size() - 1) { spr->setScale(2.0f); }
            if (completed.count(e.levelID) > 0) {
                spr->setColor(ccc3(0, 255, 0));
            }

            auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(WorldsLayer::onWorld));
            btn->setID("lvl-" + std::to_string(e.levelID));
            btn->setTag(e.levelID);
            btn->setPosition({e.x, e.y});
            btn->setEnabled(unlocked);
            menu->addChild(btn);
        }

        if (prevBtn) prevBtn->setVisible(theWorldWeAreIn > 0);
        if (nextBtn) nextBtn->setVisible(theWorldWeAreIn + 1 < worlds.size());
    }

    void onMINUSWORLD(CCObject*) {
        if (theWorldWeAreIn == 0) return;
        theWorldWeAreIn--;
        this->refreshLvls(0);
    }

    void onPLUSWORLD(CCObject*) {
        auto win = CCDirector::sharedDirector()->getWinSize();
        auto worlds = customTM(win.width, win.height);
        if (theWorldWeAreIn + 1 >= worlds.size()) return;

        if (geode::Mod::get()->getSettingValue<bool>("unlock-all")) {
            theWorldWeAreIn++;
            this->refreshLvls(0);
            return;
        }

        if (!ifSpaceUKd(worlds[theWorldWeAreIn].levels)) {
            FLAlertLayer::create(
                "Woah there!",
                "<cy>Please beat all the levels</c> <cj>before moving on to the next world!</c>",
                "OK"
            )->show();
            return;
        }
        theWorldWeAreIn++;
        this->refreshLvls(0);
    }

    void onCM(CCObject*) {
        geode::createQuickPopup(
            "Custom Maps",
            "Would you like to open the Custom Maps page?",
            "Sure!",
            "Nah",
            [](auto, bool btn1) {
                if (!btn1) {
                    web::openLinkInBrowser("https://id.jarvisdevil.com/maps/?hello=1");
                }
            }
        );
    }

    bool ifSpaceUKd(const std::vector<WorldLevel>& levels) {
        if (geode::Mod::get()->getSettingValue<bool>("unlock-all")) return true;
        cocos2d::CCArray* arr = GameLevelManager::get()->getCompletedLevels(false);
        std::set<int> completed;
        if (arr) {
            for (unsigned i = 0; i < arr->count(); ++i)
                if (auto g = typeinfo_cast<GJGameLevel*>(arr->objectAtIndex(i)))
                    completed.insert(g->m_levelID);
        }
        for (const auto& e : levels)
            if (!completed.count(e.levelID)) return false;
        return true;
    }

    void onDiscord(CCObject*) {
        web::openLinkInBrowser("https://dsc.gg/devlin");
    }

    void onBack(CCObject*) {
        GameManager::get()->fadeInMenuMusic();
        CCDirector::sharedDirector()->replaceScene(
            CCTransitionFade::create(0.5f, CreatorLayer::scene())
        );
    }

    void onWorld(CCObject* sender) {
        int id = static_cast<CCMenuItemSpriteExtra*>(sender)->getTag();
        auto win = CCDirector::sharedDirector()->getWinSize();
        auto worlds = customTM(win.width, win.height);
        for (const auto& w : worlds)
            for (const auto& e : w.levels)
                if (e.levelID == id) {
                    s_delegate.wlvl = e;
                    goto FOUND;
                }
    FOUND:
        GameLevelManager::get()->m_levelDownloadDelegate = &s_delegate;
        GameLevelManager::get()->downloadLevel(id, false, 0);
    }

    static cocos2d::CCScene* scene() {
        auto s = cocos2d::CCScene::create();
        s->addChild(WorldsLayer::create());
        return s;
    }
};

class $modify(TMCreatorLayer, CreatorLayer) {
    bool init() override {
        if (!CreatorLayer::init()) return false;

        if (auto menu = static_cast<CCMenu*>(this->getChildByID("creator-buttons-menu"))) {
            auto mapBtn = static_cast<CCMenuItemSpriteExtra*>(menu->getChildByID("map-button"));
            if (mapBtn) {
                mapBtn->setVisible(false);
            }

            auto worlds = CCSprite::create("worlds.png"_spr);
            if (worlds) {
                worlds->setScale(0.75f);
                auto worldsBtn = CCMenuItemSpriteExtra::create(worlds, this, menu_selector(TMCreatorLayer::onAdventureMap));
                worldsBtn->setID("worlds-button");
                if (mapBtn) {
                    worldsBtn->setPosition(mapBtn->getPositionX() + 2.f, mapBtn->getPositionY() - 2.f);
                }
                menu->addChild(worldsBtn);
            }
        }
        return true;
    }

    void onAdventureMap(CCObject* sender) {
        CCDirector::sharedDirector()->replaceScene(CCTransitionFade::create(0.5f, WorldsLayer::scene()));
    }
};

class $modify(TMLevelInfoLayer, LevelInfoLayer) {
    void onBack(CCObject* sender) {
        if (this->getUserObject("is-world-level"_spr)) {
            CCDirector::sharedDirector()->popSceneWithTransition(0.5f, PopTransition::kPopTransitionFade);
        } else {
            LevelInfoLayer::onBack(sender);
        }
    }
};
