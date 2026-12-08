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

    void addToggle(char const* text, bool* value, char const* key, float y) {
        auto toggle = Toggler::createWithStandardSprites(0.7f, [value, key](Toggler*, bool on) {
            *value = on;
            Mod::get()->setSavedValue<bool>(key, on);
        });
        toggle->setToggled(*value);
        toggle->setPosition({40.f, y});
        m_mainLayer->addChild(toggle);

        auto label = CCLabelBMFont::create(text, "bigFont.fnt");
        label->setScale(0.45f);
        label->setAnchorPoint({0.f, 0.5f});
        label->setPosition({62.f, y});
        m_mainLayer->addChild(label);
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

    void addArrow(char const* text, int step, float x, float y) {
        auto button = Button::createWithNode(
            ButtonSprite::create(text),
            [this, step](Button*) { this->changeSpeed(step); }
        );
        button->setScale(0.7f);
        button->setPosition({x, y});
        m_mainLayer->addChild(button);
    }

    bool init() {
        if (!Popup::init(280.f, 260.f)) return false;
        this->setTitle("Free Hack Menu");

        this->addToggle("Noclip", &hacks::noclip, "noclip", 200.f);
        this->addToggle("Show Hitboxes", &hacks::hitboxes, "hitboxes", 172.f);
        this->addToggle("No Death Effect", &hacks::noDeathEffect, "no-death-effect", 144.f);
        this->addToggle("Hide Attempts", &hacks::hideAttempts, "hide-attempts", 116.f);
        this->addToggle("Unlock All Icons", &hacks::unlockIcons, "unlock-icons", 88.f);

        m_speedLabel = CCLabelBMFont::create("", "bigFont.fnt");
        m_speedLabel->setScale(0.5f);
        m_speedLabel->setPosition({140.f, 52.f});
        m_mainLayer->addChild(m_speedLabel);
        this->updateSpeedLabel();

        this->addArrow("-", -1, 45.f, 52.f);
        this->addArrow("+", 1, 235.f, 52.f);

        auto note = CCLabelBMFont::create("Cheated attempts are not saved", "chatFont.fnt");
        note->setScale(0.6f);
        note->setPosition({140.f, 20.f});
        m_mainLayer->addChild(note);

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
