#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/Toggler.hpp>
#include <Geode/ui/Button.hpp>
#include <Geode/fmod/fmod.hpp>
#include <Geode/loader/ModEvent.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/GJGameLevel.hpp>
#include <Geode/modify/GameManager.hpp>
#include <Geode/modify/CCScheduler.hpp>

#include <algorithm>
#include <array>

using namespace geode::prelude;

// ---------------- settings ----------------

namespace hacks {
    bool noclip = false;
    bool hitboxes = false;
    bool noDeathEffect = false;
    bool hideAttempts = false;
    bool unlockIcons = false;

    constexpr std::array<float, 7> speeds = {0.25f, 0.5f, 0.75f, 1.f, 1.5f, 2.f, 3.f};
    int speedIndex = 3;

    // true once the current attempt has used a cheat
    bool tainted = false;

    float speed() {
        return speeds[speedIndex];
    }

    bool cheating() {
        return noclip || hitboxes || speedIndex != 3;
    }

    void load() {
        auto mod = Mod::get();
        noclip = mod->getSavedValue<bool>("noclip", false);
        hitboxes = mod->getSavedValue<bool>("hitboxes", false);
        noDeathEffect = mod->getSavedValue<bool>("no-death-effect", false);
        hideAttempts = mod->getSavedValue<bool>("hide-attempts", false);
        unlockIcons = mod->getSavedValue<bool>("unlock-icons", false);
        speedIndex = std::clamp<int>(
            mod->getSavedValue<int>("speed-index", 3), 0, static_cast<int>(speeds.size()) - 1
        );
    }
}

$on_mod(Loaded) {
    hacks::load();
}

// ---------------- menu ----------------

class HackPopup : public geode::Popup {
protected:
    CCLabelBMFont* m_speedLabel = nullptr;

    void addPanel(char const* title, float x, float y, float width = 146.f, float height = 314.f) {
        auto panel = CCLayerColor::create({38, 38, 38, 255}, width, height);
        panel->setPosition({x, y});
        m_mainLayer->addChild(panel, 0);

        auto header = CCLayerColor::create({229, 45, 104, 255}, width, 23.f);
        header->setPosition({0.f, height - 23.f});
        panel->addChild(header);

        auto label = CCLabelBMFont::create(title, "bigFont.fnt");
        label->setScale(0.42f);
        label->setPosition({width / 2.f, height - 11.5f});
        header->addChild(label);
    }

    void addToggle(char const* text, bool* value, char const* key, float x, float y) {
        auto toggle = Toggler::createWithStandardSprites(0.62f, [value, key](Toggler*, bool on) {
            *value = on;
            Mod::get()->setSavedValue<bool>(key, on);
        });
        toggle->setToggled(*value);
        toggle->setPosition({x + 13.f, y});
        m_mainLayer->addChild(toggle, 2);

        auto label = CCLabelBMFont::create(text, "bigFont.fnt");
        label->setScale(0.36f);
        label->setAnchorPoint({0.f, 0.5f});
        label->setPosition({x + 28.f, y});
        m_mainLayer->addChild(label, 2);
    }

    void changeSpeed(int step) {
        hacks::speedIndex = std::clamp<int>(
            hacks::speedIndex + step, 0, static_cast<int>(hacks::speeds.size()) - 1
        );
        Mod::get()->setSavedValue<int>("speed-index", hacks::speedIndex);
        this->updateSpeedLabel();
    }

    void updateSpeedLabel() {
        auto text = fmt::format("Speed: {}x", hacks::speed());
        m_speedLabel->setString(text.c_str());
    }

    void addSpeedButton(char const* text, int step, float x, float y) {
        auto button = Button::createWithNode(
            ButtonSprite::create(text),
            [this, step](Button*) { this->changeSpeed(step); }
        );
        button->setScale(0.62f);
        button->setPosition({x, y});
        m_mainLayer->addChild(button, 2);
    }

    bool init() {
        if (!Popup::init(640.f, 390.f)) return false;
        this->setTitle("NEGA MODE");

        // Four compact columns, inspired by the supplied Mega Hack layout.
        constexpr float panelY = 22.f;
        constexpr float panelW = 146.f;
        constexpr float panelH = 314.f;
        constexpr float rowTop = panelY + panelH - 57.f;
        constexpr float rowGap = 34.f;
        constexpr float col1 = 14.f;
        constexpr float col2 = 170.f;
        constexpr float col3 = 326.f;
        constexpr float col4 = 482.f;

        this->addPanel("Gameplay", col1, panelY, panelW, panelH);
        this->addToggle("Noclip", &hacks::noclip, "noclip", col1, rowTop);
        this->addToggle("Hide Attempts", &hacks::hideAttempts, "hide-attempts", col1, rowTop - rowGap);

        this->addPanel("Visual", col2, panelY, panelW, panelH);
        this->addToggle("Show Hitboxes", &hacks::hitboxes, "hitboxes", col2, rowTop);
        this->addToggle("No Death Effect", &hacks::noDeathEffect, "no-death-effect", col2, rowTop - rowGap);

        this->addPanel("Unlocks", col3, panelY, panelW, panelH);
        this->addToggle("Unlock Icons", &hacks::unlockIcons, "unlock-icons", col3, rowTop);

        this->addPanel("Speedhack", col4, panelY, panelW, panelH);
        m_speedLabel = CCLabelBMFont::create("", "bigFont.fnt");
        m_speedLabel->setScale(0.48f);
        m_speedLabel->setPosition({col4 + panelW / 2.f, rowTop - 8.f});
        m_mainLayer->addChild(m_speedLabel, 2);
        this->updateSpeedLabel();

        this->addSpeedButton("-", -1, col4 + 39.f, rowTop - 53.f);
        this->addSpeedButton("+", 1, col4 + 107.f, rowTop - 53.f);

        auto safeTitle = CCLabelBMFont::create("RUN SAFETY", "bigFont.fnt");
        safeTitle->setScale(0.38f);
        safeTitle->setPosition({col4 + panelW / 2.f, rowTop - 112.f});
        m_mainLayer->addChild(safeTitle, 2);

        auto safeNote = CCLabelBMFont::create("Cheated runs are\nmarked unsafe", "chatFont.fnt");
        safeNote->setScale(0.62f);
        safeNote->setAlignment(kCCTextAlignmentCenter);
        safeNote->setPosition({col4 + panelW / 2.f, rowTop - 151.f});
        m_mainLayer->addChild(safeNote, 2);

        auto footer = CCLabelBMFont::create("NEGA MODE  •  GEODE", "chatFont.fnt");
        footer->setScale(0.58f);
        footer->setOpacity(150);
        footer->setPosition({320.f, 9.f});
        m_mainLayer->addChild(footer, 2);

        // Animate the popup content when it first appears.
        m_mainLayer->setScale(0.88f);
        m_mainLayer->setOpacity(0);
        m_mainLayer->setCascadeOpacityEnabled(true);
        m_mainLayer->runAction(CCSpawn::create(
            CCEaseBackOut::create(CCScaleTo::create(0.24f, 1.f)),
            CCFadeTo::create(0.20f, 255),
            nullptr
        ));

        return true;
    }

public:
    static HackPopup* create() {
        auto popup = new HackPopup();
        if (popup->init()) {
            popup->autorelease();
            return popup;
        }
        delete popup;
        return nullptr;
    }
};

// ---------------- buttons to open the menu ----------------

class $modify(HackMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        auto button = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Hacks"), this, menu_selector(HackMenuLayer::onHacks)
        );
        button->setScale(0.7f);
        button->m_baseScale = 0.7f;

        auto menu = CCMenu::create();
        menu->setPosition({40.f, CCDirector::get()->getWinSize().height / 2.f});
        menu->addChild(button);
        this->addChild(menu, 100);
        return true;
    }

    void onHacks(CCObject*) {
        HackPopup::create()->show();
    }
};

class $modify(HackPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto button = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Hacks"), this, menu_selector(HackPauseLayer::onHacks)
        );
        button->setScale(0.6f);
        button->m_baseScale = 0.6f;

        auto menu = CCMenu::create();
        menu->setPosition({40.f, CCDirector::get()->getWinSize().height - 25.f});
        menu->addChild(button);
        this->addChild(menu, 100);
        handleTouchPriority(this);
    }

    void onHacks(CCObject*) {
        HackPopup::create()->show();
    }
};

// ---------------- gameplay ----------------

class $modify(HackPlayLayer, PlayLayer) {
    struct Fields {
        CCLabelBMFont* m_safeLabel = nullptr;
        bool m_drewHitboxes = false;
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        hacks::tainted = hacks::cheating();
        if (!PlayLayer::init(level, dontCreateObjects)) return false;

        auto label = CCLabelBMFont::create("SAFE MODE", "bigFont.fnt");
        label->setScale(0.3f);
        label->setOpacity(150);
        label->setAnchorPoint({0.f, 0.f});
        label->setPosition({5.f, 5.f});
        label->setVisible(hacks::tainted);
        this->addChild(label, 1000);
        m_fields->m_safeLabel = label;
        return true;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        // a checkpoint keeps progress made with cheats, so stay tainted
        if (!m_checkpointArray || m_checkpointArray->count() == 0) {
            hacks::tainted = hacks::cheating();
        }
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        if (hacks::cheating()) hacks::tainted = true;
        if (auto label = m_fields->m_safeLabel) label->setVisible(hacks::tainted);
        if (m_attemptLabel && hacks::hideAttempts) m_attemptLabel->setVisible(false);

        if (m_debugDrawNode) {
            if (hacks::hitboxes) {
                bool before = m_isDebugDrawEnabled;
                m_isDebugDrawEnabled = true;
                m_debugDrawNode->setVisible(true);
                this->updateDebugDraw();
                m_isDebugDrawEnabled = before;
                m_fields->m_drewHitboxes = true;
            }
            else if (m_fields->m_drewHitboxes) {
                m_debugDrawNode->clear();
                m_debugDrawNode->setVisible(false);
                m_fields->m_drewHitboxes = false;
            }
        }
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        // the game's anticheat spike must always be passed through
        if (hacks::noclip && object != m_anticheatSpike) {
            hacks::tainted = true;
            return;
        }
        bool testMode = m_isTestMode;
        if (hacks::tainted) m_isTestMode = true;
        PlayLayer::destroyPlayer(player, object);
        m_isTestMode = testMode;
    }

    void levelComplete() {
        bool testMode = m_isTestMode;
        if (hacks::tainted) m_isTestMode = true;
        PlayLayer::levelComplete();
        m_isTestMode = testMode;
    }

    void showNewBest(bool newReward, int orbs, int diamonds, bool demonKey, bool noRetry, bool noTitle) {
        if (hacks::tainted) return;
        PlayLayer::showNewBest(newReward, orbs, diamonds, demonKey, noRetry, noTitle);
    }
};

class $modify(GJGameLevel) {
    void savePercentage(int percent, bool isPracticeMode, int clicks, int attempts, bool isChkValid) {
        if (hacks::tainted && PlayLayer::get()) return;
        GJGameLevel::savePercentage(percent, isPracticeMode, clicks, attempts, isChkValid);
    }
};

class $modify(PlayerObject) {
    void playDeathEffect() {
        if (hacks::noDeathEffect) return;
        PlayerObject::playDeathEffect();
    }
};

class $modify(GameManager) {
    bool isIconUnlocked(int id, IconType type) {
        if (hacks::unlockIcons) return true;
        return GameManager::isIconUnlocked(id, type);
    }

    bool isColorUnlocked(int id, UnlockType type) {
        if (hacks::unlockIcons) return true;
        return GameManager::isColorUnlocked(id, type);
    }

    void reportPercentageForLevel(int levelID, int percentage, bool isPlatformer) {
        if (hacks::tainted && PlayLayer::get()) return;
        GameManager::reportPercentageForLevel(levelID, percentage, isPlatformer);
    }
};

// ---------------- speedhack ----------------

class $modify(CCScheduler) {
    void update(float dt) {
        static float appliedPitch = 1.f;
        float speed = PlayLayer::get() ? hacks::speed() : 1.f;

        // keep the music in sync with the game speed
        if (speed != appliedPitch) {
            auto audio = FMODAudioEngine::sharedEngine();
            if (audio && audio->m_backgroundMusicChannel) {
                audio->m_backgroundMusicChannel->setPitch(speed);
                appliedPitch = speed;
            }
        }

        CCScheduler::update(dt * speed);
    }
};
