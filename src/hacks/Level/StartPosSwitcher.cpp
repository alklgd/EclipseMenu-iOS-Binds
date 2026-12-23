#include <modules/config/config.hpp>
#include <modules/gui/color.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/keybind.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>
#include <modules/keybinds/manager.hpp>

#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/UILayer.hpp>
#include <Geode/cocos/actions/CCActionInterval.h>
#include <Geode/utils/cocos.hpp>
#include <modules/labels/variables.hpp>

namespace eclipse::hacks::Level {
    static std::vector<StartPosObject*> startPosObjects;
    static bool levelFinishedLoading = false;
    static int32_t currentStartPosIndex = -1;
    static cocos2d::CCSequence* startPosSwitcherSequence = nullptr;

    struct ChordCombo {
        keybinds::Keys key;
        geode::KeyboardModifier mods;
    };

    static ChordCombo decodeChord(int chord) {
        bool ctrl = (chord & 0x10000) != 0;
        bool alt = (chord & 0x20000) != 0;
        bool shift = (chord & 0x40000) != 0;

        geode::KeyboardModifier mods;
        if (ctrl) mods |= geode::KeyboardModifier::Control;
        if (alt) mods |= geode::KeyboardModifier::Alt;
        if (shift) mods |= geode::KeyboardModifier::Shift;

        return {
            keybinds::convertCocosKey(static_cast<cocos2d::enumKeyCodes>(chord & 0xFFFF)),
            mods
        };
    }

    static bool isVanillaKeybind(keybinds::KeybindProps props) {
        auto* manager = GJKeybindManager::sharedState();
        if (!manager) return false;

        for (auto action : {10016, 10017, 10018}) {
            for (auto chord : manager->chordsForAction(action)) {
                if (GJKeybindManager::isControllerChord(chord)) continue;
                auto decoded = decodeChord(chord);
                if (decoded.key == props.key && decoded.mods == props.mods)
                    return true;
            }
        }

        return false;
    }

    static void refreshStartPosObjects(PlayLayer* playLayer) {
        startPosObjects.clear();

        if (playLayer->m_startPosObjects) {
            for (auto* object : geode::cocos::CCArrayExt<StartPosObject*>(playLayer->m_startPosObjects))
                startPosObjects.push_back(object);
        }

        currentStartPosIndex = -1;
        if (playLayer->m_startPosObject) {
            auto it = std::ranges::find(startPosObjects, playLayer->m_startPosObject);
            if (it != startPosObjects.end())
                currentStartPosIndex = static_cast<int32_t>(std::distance(startPosObjects.begin(), it));
        }
    }

    class $hack(StartPosSwitcher) {
    public:
        void init() override {
            config::setIfEmpty("level.startpos_switcher", false);
            config::setIfEmpty("level.startpos_switcher.reset_camera", false);
            config::setIfEmpty<keybinds::KeybindProps>("level.startpos_switcher.previous", keybinds::Keys::Q);
            config::setIfEmpty<keybinds::KeybindProps>("level.startpos_switcher.next", keybinds::Keys::E);
            config::setIfEmpty("level.startpos_switcher.label", true);
            config::setIfEmpty("label.startpos_switcher.scale", 0.7f);
            config::setIfEmpty("label.startpos_switcher.buttons", true);
            config::setIfEmpty("label.startpos_switcher.color", gui::Color(1.f, 1.f, 1.f, 0.6f));
            config::setIfEmpty("label.startpos_switcher.alpha_mod", 0.4f);

            auto tab = gui::MenuTab::find("tab.level");

            tab->addToggle("level.startpos_switcher")
               ->handleKeybinds()->setDescription()
               ->addOptions([](auto options) {
                   options->addKeybind("level.startpos_switcher.previous", "level.startpos_switcher.previous")
                          ->setInternal()->setDefaultKey(keybinds::Keys::Q);
                   options->addKeybind("level.startpos_switcher.next", "level.startpos_switcher.next")
                          ->setInternal()->setDefaultKey(keybinds::Keys::E);
                   options->addToggle("level.startpos_switcher.reset_camera");
                   options->addInputFloat("level.startpos_switcher.delay", 0.f, 10.f, "%.2fs");
                   options->addToggle("level.startpos_switcher.label")
                          ->addOptions([](auto options) {
                              options->addInputFloat("label.startpos_switcher.scale", 0.1f, 2.f, "%.2fx");
                              options->addInputFloat("label.startpos_switcher.alpha_mod", 0.f, 1.f);
                              options->addColorComponent("label.startpos_switcher.color", true);
                              options->addToggle("label.startpos_switcher.buttons")->setDescription();
                          });
               });

            auto manager = keybinds::Manager::get();
            manager->addListener("level.startpos_switcher.previous", [](auto evt) {
                if (!evt.down) return;
                auto* playLayer = utils::get<PlayLayer>();
                if (!playLayer) return;
                if (!config::get<bool>("level.startpos_switcher", false)) return;
                if (isVanillaKeybind(evt.props)) return;
                pickStartPos(playLayer, currentStartPosIndex - 1);
            });
            manager->addListener("level.startpos_switcher.next", [](auto evt) {
                if (!evt.down) return;
                auto* playLayer = utils::get<PlayLayer>();
                if (!playLayer) return;
                if (!config::get<bool>("level.startpos_switcher", false)) return;
                if (isVanillaKeybind(evt.props)) return;
                pickStartPos(playLayer, currentStartPosIndex + 1);
            });
        }

        static void pickStartPos(PlayLayer* playLayer, int32_t index) {
            if (startPosObjects.empty() || !levelFinishedLoading) return;

            auto count = static_cast<int32_t>(startPosObjects.size());
            if (index >= count)
                index = -1;
            else if (index < -1)
                index = count - 1;

            currentStartPosIndex = index;
            auto func = [index] {
                startPosSwitcherSequence = nullptr;
                PlayLayer* playLayer = utils::get<PlayLayer>();
                if (!playLayer) return;
                playLayer->m_activatedCheckpoint = nullptr;

                auto* startPos = index >= 0 && index < static_cast<int32_t>(startPosObjects.size())
                    ? startPosObjects[index] : nullptr;
                playLayer->switchToStartPosObject(startPos);

                auto* scene = utils::get<cocos2d::CCScene>();
                auto* pauseLayer = scene ? scene->getChildByType<PauseLayer>(0) : nullptr;
                if (pauseLayer && pauseLayer->m_startPositions) {
                    pauseLayer->startPosSelected(nullptr, index + 1, startPos);
                    pauseLayer->m_isEditorLevel = false;
                }
            };

            float delay = config::get<double>("level.startpos_switcher.delay", 0.f);
            if(delay <= 0.f) return func();

            if(startPosSwitcherSequence) playLayer->stopAction(startPosSwitcherSequence);

            startPosSwitcherSequence = cocos2d::CCSequence::createWithTwoActions(
                cocos2d::CCDelayTime::create(delay),
                geode::cocos::CallFuncExt::create(func)
            );
            playLayer->runAction(startPosSwitcherSequence);
        }

        [[nodiscard]] const char* getId() const override { return "StartPos Switcher"; }
    };

    REGISTER_HACK(StartPosSwitcher)

    class StartposSwitcherNode : public cocos2d::CCMenu {
    public:
        static StartposSwitcherNode* create(PlayLayer* playLayer) {
            auto* ret = new StartposSwitcherNode;
            if (ret->init(playLayer)) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }

        bool init(PlayLayer* playLayer) {
            if (!CCMenu::init()) return false;

            m_playLayer = playLayer;

            m_previous = CCMenuItemSpriteExtra::create(
                cocos2d::CCSprite::createWithSpriteFrameName("GJ_arrow_02_001.png"),
                this, menu_selector(StartposSwitcherNode::onPrevious)
            );
            m_previous->setID("arrow-previous");

            auto* sprite = cocos2d::CCSprite::createWithSpriteFrameName("GJ_arrow_02_001.png");
            m_next = CCMenuItemSpriteExtra::create(sprite, this, menu_selector(StartposSwitcherNode::onNext));
            sprite->setFlipX(true);
            m_next->setID("arrow-next");

            m_labelText = fmt::format("{}/{}", currentStartPosIndex + 1, startPosObjects.size());
            m_label = cocos2d::CCLabelBMFont::create(m_labelText.c_str(), "bigFont.fnt");
            m_label->setID("label");

            m_caption = geode::Label::create("bigFont.fnt");
            m_caption->setID("caption");
            m_caption->setLimitLabelWidth(90.f, 0.5f);

            m_previous->setPosition(-65.0f, 0.0f);
            m_next->setPosition(65.0f, 0.0f);
            m_label->setPosition(0.0f, 0.0f);

            auto scale = config::get<double>("label.startpos_switcher.scale", 0.7f);
            auto winSize = utils::get<cocos2d::CCDirector>()->getWinSize();
            this->setPosition(winSize.width / 2.f, 30.f * scale);
            this->setAnchorPoint({0.f, 0.f});

            auto node = cocos2d::CCNodeRGBA::create();
            node->setContentSize({90.f, 50.f});
            node->setAnchorPoint({0.5f, 0.5f});
            node->setCascadeOpacityEnabled(true);
            m_labelContainer = node;

            node->addChild(m_label);
            node->addChild(m_caption);

            node->setLayout(
                geode::SimpleColumnLayout::create()
                    ->setMainAxisAlignment(geode::MainAxisAlignment::Center)
                    ->setMainAxisScaling(geode::AxisScaling::ScaleDownGaps)
            );

            this->addChild(m_previous);
            this->addChild(m_next);
            this->addChild(node);

            auto color = config::get<gui::Color>("label.startpos_switcher.color", gui::Color(1.f, 1.f, 1.f, 0.6f));
            auto buttons = config::get<bool>("label.startpos_switcher.buttons", true);

            this->setScale(scale);
            m_label->setColor(color.toCCColor3B());
            m_caption->setColor(color.toCCColor3B());
            this->setOpacity(color.a * 255);
            m_previous->setVisible(buttons);
            m_next->setVisible(buttons);

            this->schedule(schedule_selector(StartposSwitcherNode::update), 0.f);
            this->updateStartPosName();

            return true;
        }

        void onPrevious(CCObject* sender) {
            StartPosSwitcher::pickStartPos(m_playLayer, currentStartPosIndex - 1);
        }

        void onNext(CCObject* sender) {
            StartPosSwitcher::pickStartPos(m_playLayer, currentStartPosIndex + 1);
        }

        void disableCaption() {
            m_caption->setText("");
            m_caption->setVisible(false);
            m_labelContainer->updateLayout();
        }

        void updateStartPosName() {
            auto sp = m_playLayer->m_startPosObject;
            if (!sp) {
                return this->disableCaption();
            }

            auto settings = sp->m_startSettings;
            if (!settings) {
                return this->disableCaption();
            }

            auto name = sp->getDisplayName();

            if (!name.empty() && name != "Unnamed") {
                m_caption->setText(fmt::format("({})", name));
                m_caption->setVisible(true);
                m_labelContainer->updateLayout();
            } else {
                this->disableCaption();
            }
        }

        void setVisibility(bool visible) {
            m_label->setVisible(visible);
            m_caption->setVisible(visible);
            bool buttons = !visible ? false : config::get<bool>("label.startpos_switcher.buttons", true);
            m_previous->setVisible(buttons);
            m_next->setVisible(buttons);
        }

        void update(float dt) override {
            if (!config::get<"level.startpos_switcher", bool>() ||
                !config::get<"level.startpos_switcher.label", bool>(true)) {
                setVisibility(false);
                m_timeSinceAction = 0.f;
                return;
            }

            setVisibility(true);
            m_timeSinceAction += dt;

            // Update scale and color
            auto scale = config::get<"label.startpos_switcher.scale", double>(0.7f);
            auto color = config::get<"label.startpos_switcher.color", gui::Color>(gui::Color(1.f, 1.f, 1.f, 0.6f));
            this->setScale(scale);
            m_label->setColor(color.toCCColor3B());
            m_caption->setColor(color.toCCColor3B());

            constexpr float animationTime = 0.5f;
            if (m_timeSinceAction < 3.f) {
                this->setOpacity(color.a * 255);
            } else {
                auto opacityMod = 1.f - config::get<"label.startpos_switcher.alpha_mod", double>(0.4f);
                auto clampedTime = std::clamp(m_timeSinceAction - 3.f, 0.f, animationTime) / animationTime;
                auto modifier = 1.f - (clampedTime * opacityMod);
                this->setOpacity(color.a * 255 * modifier);
            }

            // Center the node on the screen (center bottom)
            auto winSize = utils::get<cocos2d::CCDirector>()->getWinSize();
            this->setPosition(winSize.width / 2.f, 30.f * scale);

            auto label = fmt::format("{}/{}", currentStartPosIndex + 1, startPosObjects.size());
            if (label != m_labelText) {
                m_labelText = label;
                m_label->setCString(m_labelText.c_str());
                this->updateStartPosName();
                m_timeSinceAction = 0.f;
            }
        }

    private:
        CCMenuItemSpriteExtra* m_previous{};
        CCMenuItemSpriteExtra* m_next{};
        cocos2d::CCLabelBMFont* m_label{};
        geode::Label* m_caption{};
        cocos2d::CCNodeRGBA* m_labelContainer{};
        PlayLayer* m_playLayer{};
        std::string m_labelText;
        float m_timeSinceAction = 0.f;
    };

    class $modify(StartPosSwitcherPLHook, PlayLayer) {
        bool init(GJGameLevel* level, bool dontCreateObjects) {
            levelFinishedLoading = false;
            startPosObjects.clear();

            return PlayLayer::init(level, dontCreateObjects);
        }

        void resetLevel() {
            if (!config::get<"level.startpos_switcher", bool>()) {
                PlayLayer::resetLevel();
                return;
            }

            if (config::get<"level.startpos_switcher.reset_camera", bool>()) {
                for (auto* obj : startPosObjects)
                    obj->m_startSettings->m_resetCamera = true;
            }

            PlayLayer::resetLevel();
            refreshStartPosObjects(this);
        }

        void setupHasCompleted() {
            PlayLayer::setupHasCompleted();

            refreshStartPosObjects(this);
            levelFinishedLoading = true;

            if (startPosObjects.empty()) return;

            auto* switcher = StartposSwitcherNode::create(this);
            if (!switcher) return;
            switcher->setID("startpos-switcher"_spr);
            if (auto uiMenu = utils::getEclipseUILayer()) {
                uiMenu->addChild(switcher, 1000);
            } else { // fallback
                m_uiLayer->addChild(switcher, 1000);
            }
        }
    };

    class $modify(StartPosSwitcherGJBGLHook, GJBaseGameLayer) {
        ALL_DELEGATES_AND_SAFE_PRIO("level.startpos_switcher")

        cocos2d::CCArray* getStartPosObjectsForCurrentMode() {
            auto* objects = cocos2d::CCArray::create();
            if (m_startPosObjects)
                objects->addObjectsFromArray(m_startPosObjects);
            return objects;
        }
    };

    class $modify(StartPosSwitcherUILayerHook, UILayer) {
        ALL_DELEGATES_AND_SAFE_PRIO("level.startpos_switcher")

        bool handleAction(int action, bool down, double timestamp) override {
            bool result = UILayer::handleAction(action, down, timestamp);

            if (down && action >= 10016 && action <= 10018) {
                if (auto* playLayer = utils::get<PlayLayer>())
                    refreshStartPosObjects(playLayer);
            }

            return result;
        }
    };

    class $modify(StartPosSwitcherPauseHook, PauseLayer) {
        void onChangeStartpos(CCObject* sender) {
            PauseLayer::onChangeStartpos(sender);
            currentStartPosIndex = m_startPosIndex - 1;
        }
    };
}
