#include <Geode/Geode.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>
#include <Geode/utils/web.hpp>
#include <matjson.hpp>
#include <sstream>
#include <string>

using namespace geode::prelude;

class AILevelCreatorPopup : public geode::Popup {
protected:
    TextInput* m_promptInput = nullptr;
    CCLabelBMFont* m_statusLabel = nullptr;
    async::TaskHolder<web::WebResponse> m_webListener;

    bool setup() {
        this->setTitle("AI Level & Deco (Gemini)");
        auto winSize = m_mainLayer->getContentSize();

        auto infoLabel = CCLabelBMFont::create(
            "Descreva o level, estilo de deco, BG e triggers:",
            "bigFont.fnt"
        );
        infoLabel->setScale(0.42f);
        infoLabel->setPosition({winSize.width / 2.f, winSize.height - 52.f});
        m_mainLayer->addChild(infoLabel);

        m_promptInput = TextInput::create(winSize.width - 50.f, "Ex: Hell theme, saltos, wave, BG escuro, trigger azul...");
        m_promptInput->setPosition({winSize.width / 2.f, winSize.height - 95.f});
        m_promptInput->setString("Fase estilo neon/cyber com blocos, espinhos, portal de wave e trigger de cor azul");
        m_mainLayer->addChild(m_promptInput);

        m_statusLabel = CCLabelBMFont::create("Configure a API Key nas Settings do mod!", "chatFont.fnt");
        m_statusLabel->setScale(0.65f);
        m_statusLabel->setPosition({winSize.width / 2.f, 78.f});
        m_mainLayer->addChild(m_statusLabel);

        auto menu = CCMenu::create();
        menu->setPosition({winSize.width / 2.f, 40.f});

        auto genSpr = ButtonSprite::create("Gerar com IA", "goldFont.fnt", "GJ_button_01.png", 0.8f);
        genSpr->setScale(0.75f);
        auto genBtn = CCMenuItemSpriteExtra::create(
            genSpr,
            this,
            menu_selector(AILevelCreatorPopup::onGenerateClicked)
        );
        menu->addChild(genBtn);
        m_mainLayer->addChild(menu);

        return true;
    }

    void setStatus(const std::string& msg) {
        if (m_statusLabel) {
            m_statusLabel->setString(msg.c_str());
        }
    }

    void onGenerateClicked(CCObject*) {
        auto apiKey = Mod::get()->getSettingValue<std::string>("gemini-api-key");
        auto model = Mod::get()->getSettingValue<std::string>("gemini-model");
        if (model.empty()) {
            model = "gemini-2.5-flash";
        }

        if (apiKey.empty()) {
            setStatus("ERRO: Cole sua Gemini API Key nas Settings!");
            Notification::create("Falta a Gemini API Key nas Settings do mod!", NotificationIcon::Warning, 1.5f)->show();
            return;
        }

        std::string userPrompt = m_promptInput ? m_promptInput->getString() : "";
        if (userPrompt.empty()) {
            userPrompt = "Crie um trecho divertido de Geometry Dash com blocos, espinhos e decoracao.";
        }

        setStatus("Chamando Gemini...");

        std::string systemInstruction =
            "Voce e um gerador de niveis de Geometry Dash 2.2. "
            "Responda APENAS com JSON puro (sem markdown, sem ```), neste formato exato:\n"
            "{\"bg\":0,\"ground\":0,\"objects\":[{\"id\":1,\"x\":150,\"y\":105,\"scale\":1.0,\"rot\":0}]}\n"
            "Use IDs comuns de GD: 1=bloco solido padrao, 8=espinho padrao, 12=portal cubo, 13=portal ship, 660=portal wave, 899=color trigger.\n"
            "Mantenha y >= 105 (chao e 105), x comecando em 150 e avancando de 30 em 30 ate ~1200, maximo de 35 objetos para manter performance.";

        auto sysParts = matjson::Value::array();
        sysParts.push(matjson::makeObject({{"text", systemInstruction}}));

        auto userParts = matjson::Value::array();
        userParts.push(matjson::makeObject({{"text", userPrompt}}));

        auto contentsArr = matjson::Value::array();
        contentsArr.push(matjson::makeObject({
            {"parts", userParts}
        }));

        matjson::Value body = matjson::makeObject({
            {"system_instruction", matjson::makeObject({
                {"parts", sysParts}
            })},
            {"contents", contentsArr},
            {"generationConfig", matjson::makeObject({
                {"responseMimeType", "application/json"}
            })}
        });

        std::string url = fmt::format(
            "[https://generativelanguage.googleapis.com/v1beta/models/](https://generativelanguage.googleapis.com/v1beta/models/){}:generateContent?key={}",
            model,
            apiKey
        );

        auto req = web::WebRequest();
        req.header("Content-Type", "application/json");
        req.bodyJSON(body);

        m_webListener.spawn(
            req.post(url),
            [this](web::WebResponse res) {
                if (!res.ok()) {
                    auto errMsg = res.errorMessage();
                    setStatus(fmt::format("Erro {}: {}", res.code(), errMsg));
                    Notification::create(fmt::format("Rede ({}): {}", res.code(), errMsg), NotificationIcon::Error, 2.0f)->show();
                    return;
                }

                auto jsonRes = res.json();
                if (!jsonRes) {
                    setStatus("Resposta invalida do Gemini");
                    return;
                }

                auto parsed = jsonRes.unwrap();
                auto candidates = parsed["candidates"];
                if (!candidates.isArray() || candidates.size() == 0) {
                    setStatus("Gemini nao retornou candidates");
                    return;
                }

                auto textVal = candidates[0]["content"]["parts"][0]["text"];
                if (!textVal.isString()) {
                    setStatus("Sem texto na resposta do Gemini");
                    return;
                }

                std::string rawText = textVal.asString().unwrapOr("");
                this->applyGeneratedLevelData(rawText);
            }
        );
    }

    void applyGeneratedLevelData(const std::string& rawText) {
        auto editor = LevelEditorLayer::get();
        if (!editor) {
            setStatus("Abra um level no Editor primeiro!");
            return;
        }

        // Limpa possiveis cercas ```json caso o modelo inclua
        std::string cleaned = rawText;
        auto startBrace = cleaned.find('{');
        auto endBrace = cleaned.rfind('}');
        if (startBrace != std::string::npos && endBrace != std::string::npos && endBrace >= startBrace) {
            cleaned = cleaned.substr(startBrace, endBrace - startBrace + 1);
        }

        auto levelJsonRes = matjson::parse(cleaned);
        if (!levelJsonRes) {
            setStatus("JSON da IA veio mal formatado");
            Notification::create("Erro ao ler JSON da IA!", NotificationIcon::Error, 1.5f)->show();
            return;
        }

        auto lvlJson = levelJsonRes.unwrap();

        if (lvlJson["bg"].isNumber()) {
            int bgId = lvlJson["bg"].asInt().unwrapOr(0);
            if (editor->m_levelSettings) {
                editor->m_levelSettings->m_backgroundIndex = bgId;
            }
        }
        if (lvlJson["ground"].isNumber()) {
            int gId = lvlJson["ground"].asInt().unwrapOr(0);
            if (editor->m_levelSettings) {
                editor->m_levelSettings->m_groundIndex = gId;
            }
        }

        int createdCount = 0;
        auto objs = lvlJson["objects"];
        if (objs.isArray()) {
            for (size_t i = 0; i < objs.size() && i < 50; ++i) {
                auto item = objs[i];
                int objId = item["id"].asInt().unwrapOr(1);
                float x = static_cast<float>(item["x"].asDouble().unwrapOr(150.0 + i * 30.0));
                float y = static_cast<float>(item["y"].asDouble().unwrapOr(105.0));
                float scale = static_cast<float>(item["scale"].asDouble().unwrapOr(1.0));
                float rot = static_cast<float>(item["rot"].asDouble().unwrapOr(0.0));

                if (auto obj = editor->createObject(objId, {x, y}, false)) {
                    obj->setScale(scale);
                    obj->setRotation(rot);
                    ++createdCount;
                }
            }
        }

        setStatus(fmt::format("Criados {} objetos no level!", createdCount));
        Notification::create(fmt::format("IA gerou {} objetos!", createdCount), NotificationIcon::Success, 1.5f)->show();
    }

public:
    static AILevelCreatorPopup* create() {
        auto ret = new AILevelCreatorPopup();
        if (ret && ret->init(420.f, 220.f)) {
            ret->setup();
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

class $modify(MyEditorPauseLayer, EditorPauseLayer) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorPauseLayer::init(editorLayer)) return false;

        auto spr = ButtonSprite::create("AI Deco", "goldFont.fnt", "GJ_button_01.png", 0.7f);
        spr->setScale(0.65f);
        auto btn = CCMenuItemSpriteExtra::create(
            spr,
            this,
            menu_selector(MyEditorPauseLayer::onOpenAILevelCreator)
        );
        btn->setID("ai-level-creator-btn"_spr);

        if (auto menu = this->getChildByID("actions-menu")) {
            menu->addChild(btn);
            menu->updateLayout();
        } else {
            auto winSize = CCDirector::sharedDirector()->getWinSize();
            auto fallbackMenu = CCMenu::create();
            fallbackMenu->setPosition({winSize.width - 65.f, winSize.height - 55.f});
            fallbackMenu->setZOrder(100);
            fallbackMenu->addChild(btn);
            this->addChild(fallbackMenu);
        }

        return true;
    }

    void onOpenAILevelCreator(CCObject*) {
        if (auto popup = AILevelCreatorPopup::create()) {
            popup->show();
        }
    }
};
