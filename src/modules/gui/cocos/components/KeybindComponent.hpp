#pragma once
#include "BaseComponentNode.hpp"

#include <modules/config/config.hpp>
#include <modules/gui/cocos/nodes/CCMenuItemExt.hpp>
#include <modules/gui/components/keybind.hpp>
#include <modules/keybinds/manager.hpp>

namespace eclipse::gui::cocos {
    class KeybindCaptureState {
    public:
        static void ensureListener() {
            if (s_registered) return;
            s_registered = true;
            keybinds::Manager::get()->registerGlobalListener([](keybinds::KeyEvent event) {
                if (!s_activeOwner) return false;
                if (event.props.key == keybinds::Keys::MouseLeft) return false;
                if (event.props.key == keybinds::Keys::Unknown) return false;
                if (!event.down) {
                    s_capturedKey = event.props;
                }
                return true;
            });
        }

        static void begin(void* owner) {
            ensureListener();
            s_activeOwner = owner;
            s_capturedKey = {};
        }

        static void end(void* owner) {
            if (s_activeOwner == owner) {
                s_activeOwner = nullptr;
                s_capturedKey = {};
            }
        }

        static keybinds::KeybindProps take(void* owner) {
            if (s_activeOwner != owner) return {};
            auto key = s_capturedKey;
            if (key.key != keybinds::Keys::None) {
                s_capturedKey = {};
            }
            return key;
        }

    private:
        inline static void* s_activeOwner = nullptr;
        inline static keybinds::KeybindProps s_capturedKey = {};
        inline static bool s_registered = false;
    };

    class KeybindComponentNode : public BaseComponentNode<KeybindComponentNode, cocos2d::CCMenu, KeybindComponent, float> {
    protected:
        TranslatedLabel* m_keyName{};
        CCMenuItemSpriteExtra* m_resetBtn{};

        friend class SelectKeybindPopup;
    public:
        bool init(float width);

        void onDelete(CCObject*);
    };

    class SelectKeybindPopup : public geode::Popup {
    public:
        static SelectKeybindPopup* create(keybinds::KeybindProps initialKey, KeybindComponentNode* btn) {
            auto ret = new SelectKeybindPopup();
            if (ret->init(initialKey, btn)) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }

    private:
        bool init(keybinds::KeybindProps initialKey, KeybindComponentNode* btn) {
            if (!Popup::init(260.f, 120.f, "GJ_square02.png")) return false;

            m_keybindNode = btn;
            m_initialKey = initialKey;

            auto label = TranslatedLabel::create("keybinds.press-key");
            label->setID("title"_spr);
            label->limitLabelWidth(m_size.width - 30.f, 1.f, 0.25f);
            m_mainLayer->addChildAtPosition(label, geode::Anchor::Center);

            KeybindCaptureState::begin(this);
            this->scheduleUpdate();

            return true;
        }

        void triggerChange(keybinds::KeybindProps key) const {
            auto& component = m_keybindNode->m_component;
            config::set(component->getId(), key);
            component->triggerCallback(key);

            // some callbacks might change the key, so just fetch it again
            key = config::get<keybinds::KeybindProps>(component->getId(), keybinds::Keys::None);
            m_keybindNode->m_keyName->setString(keybinds::keyToString(key));

            if (m_keybindNode->m_resetBtn) {
                m_keybindNode->m_resetBtn->setVisible(key != component->getDefaultKey());
            }
        }

        void onExit() override {
            KeybindCaptureState::end(this);
            Popup::onExit();
            if (m_waitingForInput) {
                this->triggerChange(m_initialKey);
            }
        }

        void update(float) override {
            // do not allow input if the close button is selected
            if (m_closeBtn->isSelected()) {
                m_ignoreInput = true;
                return;
            }

            if (m_ignoreInput) {
                // wait until the mouse button is released
                m_ignoreInput = keybinds::isKeyDown(keybinds::Keys::MouseLeft);
                return;
            }

            if (keybinds::isKeyDown(keybinds::Keys::Escape)) {
                KeybindCaptureState::end(this);
                this->onClose(nullptr);
                return;
            }

            if (auto releasedKey = KeybindCaptureState::take(this); releasedKey.key != keybinds::Keys::None) {
                m_waitingForInput = false;
                KeybindCaptureState::end(this);
                this->triggerChange(releasedKey);
                this->onClose(nullptr);
            }
        }

        geode::Ref<KeybindComponentNode> m_keybindNode;
        keybinds::KeybindProps m_initialKey = keybinds::Keys::None;
        bool m_waitingForInput = false;
        bool m_ignoreInput = false;
    };

    inline bool isModuleKeybindActive(std::string_view keybindId) {
        auto kb = keybinds::Manager::get()->getKeybind(keybindId);
        return kb.has_value() && kb->get().isInitialized() && kb->get().getKey().key != keybinds::Keys::None;
    }

    class ModuleKeybindPopup : public geode::Popup {
    public:
        static ModuleKeybindPopup* create(
            std::string keybindId,
            std::string title,
            Function<void(bool)>&& onChanged
        ) {
            auto ret = new ModuleKeybindPopup();
            if (ret->init(std::move(keybindId), std::move(title), std::move(onChanged))) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }

    private:
        bool init(std::string keybindId, std::string title, Function<void(bool)>&& onChanged) {
            if (!Popup::init(290.f, 155.f, "GJ_square02.png")) return false;

            m_keybindId = std::move(keybindId);
            m_onChanged = std::move(onChanged);

            auto const tm = ThemeManager::get();
            auto mgr = keybinds::Manager::get();
            keybinds::KeybindProps currentKey = keybinds::Keys::None;
            bool isActive = false;
            if (auto kb = mgr->getKeybind(m_keybindId); kb.has_value()) {
                isActive = kb->get().isInitialized();
                if (isActive) {
                    currentKey = kb->get().getKey();
                }
            }

            auto titleLabel = TranslatedLabel::create(title);
            titleLabel->setID("module-title"_spr);
            titleLabel->limitLabelWidth(m_size.width - 40.f, 1.0f, 0.25f);
            m_mainLayer->addChildAtPosition(titleLabel, geode::Anchor::Top, { 0.f, -24.f });

            auto currentStr = fmt::format(
                "Current: {}",
                currentKey.key == keybinds::Keys::None ? "None" : keybinds::keyToString(currentKey)
            );
            auto currentLabel = TranslatedLabel::createRaw(currentStr);
            currentLabel->setID("current-bind"_spr);
            currentLabel->limitLabelWidth(m_size.width - 36.f, 0.85f, 0.25f);
            currentLabel->setColor(
                (currentKey.key == keybinds::Keys::None ? tm->getDisabledColor() : tm->getSearchedColor()).toCCColor3B()
            );
            m_mainLayer->addChildAtPosition(currentLabel, geode::Anchor::Center, { 0.f, 14.f });

            auto promptLabel = TranslatedLabel::createRaw("Press any controller button or key...");
            promptLabel->setID("prompt"_spr);
            promptLabel->limitLabelWidth(m_size.width - 30.f, 0.78f, 0.25f);
            m_mainLayer->addChildAtPosition(promptLabel, geode::Anchor::Center, { 0.f, -12.f });

            auto btnMenu = cocos2d::CCMenu::create();
            btnMenu->setContentSize({ m_size.width - 30.f, 30.f });

            auto makeBtn = [&](char const* text, float btnWidth, Function<void(CCMenuItemSpriteExtraPro*)>&& cb) {
                auto bg = geode::NineSlice::create("square02b_001.png", { 0.0f, 0.0f, 80.0f, 80.0f });
                bg->setContentSize({ btnWidth, 26.f });
                bg->setColor(tm->getButtonBackgroundColor().toCCColor3B());
                auto lbl = TranslatedLabel::createRaw(text);
                lbl->setColor(tm->getButtonForegroundColor().toCCColor3B());
                lbl->limitLabelWidth(btnWidth - 12.f, 0.75f, 0.2f);
                bg->addChildAtPosition(lbl, geode::Anchor::Center);
                auto item = createSpriteExtra(bg, std::move(cb));
                item->m_scaleMultiplier = 1.08f;
                return item;
            };

            if (isActive || currentKey.key != keybinds::Keys::None) {
                auto clearBtn = makeBtn("Clear Bind", 98.f, [this](auto) {
                    auto manager = keybinds::Manager::get();
                    if (auto kb = manager->getKeybind(m_keybindId); kb.has_value()) {
                        kb->get().setKey(keybinds::Keys::None);
                    }
                    manager->setKeybindState(m_keybindId, false);
                    KeybindCaptureState::end(this);
                    if (m_onChanged) m_onChanged(false);
                    this->onClose(nullptr);
                });
                btnMenu->addChild(clearBtn);
            }

            auto cancelBtn = makeBtn("Cancel", 86.f, [this](auto) {
                KeybindCaptureState::end(this);
                this->onClose(nullptr);
            });
            btnMenu->addChild(cancelBtn);

            btnMenu->setLayout(
                geode::RowLayout::create()
                    ->setGap(12.f)
                    ->setAxisAlignment(geode::AxisAlignment::Center)
            );
            m_mainLayer->addChildAtPosition(btnMenu, geode::Anchor::Bottom, { 0.f, 24.f });

            KeybindCaptureState::begin(this);
            this->scheduleUpdate();
            return true;
        }

        void onExit() override {
            KeybindCaptureState::end(this);
            Popup::onExit();
        }

        void update(float) override {
            if (m_closeBtn->isSelected()) {
                m_ignoreInput = true;
                return;
            }

            if (m_ignoreInput) {
                m_ignoreInput = keybinds::isKeyDown(keybinds::Keys::MouseLeft);
                return;
            }

            if (keybinds::isKeyDown(keybinds::Keys::Escape)) {
                KeybindCaptureState::end(this);
                this->onClose(nullptr);
                return;
            }

            if (auto releasedKey = KeybindCaptureState::take(this); releasedKey.key != keybinds::Keys::None) {
                KeybindCaptureState::end(this);
                auto manager = keybinds::Manager::get();
                config::set(fmt::format("keybind.{}.key", m_keybindId), releasedKey);
                manager->setKeybindState(m_keybindId, true);
                if (auto kb = manager->getKeybind(m_keybindId); kb.has_value()) {
                    kb->get().setKey(releasedKey);
                }
                if (m_onChanged) m_onChanged(true);
                this->onClose(nullptr);
            }
        }

        std::string m_keybindId;
        Function<void(bool)> m_onChanged;
        bool m_ignoreInput = false;
    };

    inline void applyModuleKeybindButtonStyle(cocos2d::CCSprite* box, bool bound) {
        if (!box) return;
        auto const tm = ThemeManager::get();
        box->setCascadeOpacityEnabled(true);
        box->setOpacity(bound ? 255 : 135);
        box->setColor(tm->getCheckboxBackgroundColor().toCCColor3B());
        if (auto children = box->getChildren(); children && children->count() > 0) {
            if (auto inner = static_cast<cocos2d::CCSprite*>(children->objectAtIndex(0))) {
                inner->setColor(
                    (bound ? tm->getSearchedColor() : tm->getCheckboxCheckmarkColor()).toCCColor3B()
                );
            }
        }
    }

    inline CCMenuItemSpriteExtraPro* createModuleKeybindButton(
        std::string keybindId,
        std::string title,
        float scale = 0.35f
    ) {
        auto const tm = ThemeManager::get();
        auto box = cocos2d::CCSprite::createWithSpriteFrameName("rectangle.png"_spr);
        box->setScale(scale);
        auto inner = cocos2d::CCSprite::createWithSpriteFrameName("tab_keybinds.png"_spr);
        inner->setScale(1.15f);
        box->addChildAtPosition(inner, geode::Anchor::Center);
        box->setColor(tm->getCheckboxBackgroundColor().toCCColor3B());
        applyModuleKeybindButtonStyle(box, isModuleKeybindActive(keybindId));

        geode::Ref<cocos2d::CCSprite> boxRef = box;
        auto btn = createSpriteExtra(
            box,
            [keybindId = std::move(keybindId), title = std::move(title), boxRef](auto) {
                ModuleKeybindPopup::create(
                    keybindId,
                    title,
                    [boxRef](bool bound) {
                        applyModuleKeybindButtonStyle(boxRef.data(), bound);
                    }
                )->show();
            }
        );
        btn->setAnchorPoint({ 0.5f, 0.5f });
        btn->setID("keybind-btn"_spr);
        return btn;
    }

    inline bool KeybindComponentNode::init(float width) {
        if (!CCMenu::init()) return false;

        this->setID(fmt::format("keybind-{}"_spr, m_component->getId()));
        this->setContentSize({ width, 28.f });

        auto label = TranslatedLabel::create(m_component->getTitle());
        label->setAnchorPoint({ 0, 0.5f });
        label->limitLabelWidth(width * 0.5f, 1.f, 0.1f);
        label->setID("label"_spr);
        this->addChildAtPosition(label, geode::Anchor::Left, { 5.f, 0.f });

        auto offset = 0.f;
        if (m_component->canDelete()) {
            auto spr = cocos2d::CCSprite::createWithSpriteFrameName("trashbin.png"_spr);
            spr->setScale(0.4f);
            auto deleteBtn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(KeybindComponentNode::onDelete));
            deleteBtn->setID("delete"_spr);
            offset = -deleteBtn->getContentWidth() / 2;
            this->addChildAtPosition(deleteBtn, geode::Anchor::Right, { offset - 5.f, 0.f });
            offset = offset * 2 - 5.f;
        }

        auto key = config::get<keybinds::KeybindProps>(m_component->getId(), keybinds::Keys::None);
        m_keyName = TranslatedLabel::createRaw(keybinds::keyToString(key));
        m_keyName->setScale(1.2f);

        auto btnWidth = width * 0.3f;
        auto btnSprite = geode::NineSlice::create("square02b_001.png", { 0.0f, 0.0f, 80.0f, 80.0f });
        btnSprite->setContentSize({ btnWidth * (1.f / 0.75f), 36.f });
        btnSprite->setScale(0.6f);
        btnSprite->addChildAtPosition(m_keyName, geode::Anchor::Center);
        m_keyName->limitLabelWidth(btnWidth * (1.f / 0.75f) * 0.9f, 1.2f, 0.1f);

        auto tm = ThemeManager::get();
        btnSprite->setColor(tm->getButtonBackgroundColor().toCCColor3B());
        m_keyName->setColor(tm->getButtonForegroundColor().toCCColor3B());

        offset -= btnWidth / 2.5;

        auto btn = createSpriteExtra(
            btnSprite,
            [this](auto) {
                SelectKeybindPopup::create(
                    config::get<keybinds::KeybindProps>(m_component->getId(), keybinds::Keys::None),
                    this
                )->show();
            }
        );
        btn->m_scaleMultiplier = 1.1f;
        btn->setID("keybind"_spr);
        this->addChildAtPosition(btn, geode::Anchor::Right, { offset - 5.f, 0.f });
        offset -= btnWidth / 2;

        if (m_component->getDefaultKey() != keybinds::Keys::None) {
            m_resetBtn = createSpriteExtraWithFrame(
                "reset.png"_spr, 0.3f,
                [this](auto) {
                    auto key = m_component->getDefaultKey();
                    config::set(m_component->getId(), key);
                    m_keyName->setString(keybinds::keyToString(key));
                    m_component->triggerCallback(key);
                    m_resetBtn->setVisible(false);
                }
            );
            m_resetBtn->setID("reset"_spr);
            m_resetBtn->setVisible(key != m_component->getDefaultKey());
            this->addChildAtPosition(m_resetBtn, geode::Anchor::Right, { offset - 15.f, 0.f });
        }

        return true;
    }

    inline void KeybindComponentNode::onDelete(CCObject*) {
        config::set<keybinds::KeybindProps>(m_component->getId(), keybinds::Keys::None);
        m_keyName->setString(keybinds::keyToString(keybinds::Keys::None));
        m_component->triggerCallback(keybinds::Keys::None);
    }
}
