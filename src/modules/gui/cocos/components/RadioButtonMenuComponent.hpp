#pragma once
#include <modules/gui/cocos/nodes/FallbackBMFont.hpp>

#include <modules/gui/components/radio.hpp>
#include <modules/gui/theming/manager.hpp>

namespace eclipse::gui::cocos {
    class RadioButtonsMenuNode : public cocos2d::CCNode {
    protected:
        std::vector<RadioButtonComponent*> m_radioButtons;
        std::vector<std::pair<CCMenuItemToggler*, int>> m_toggles;

    public:
        static cocos2d::CCSprite* createRadioButton(bool check) {
            auto const tm = ThemeManager::get();
            auto box = cocos2d::CCSprite::createWithSpriteFrameName("circle.png"_spr);
            box->setScale(0.45f);
            if (check) {
                auto checkmark = cocos2d::CCSprite::createWithSpriteFrameName("circle.png"_spr);
                checkmark->setScale(0.7f);
                box->addChildAtPosition(checkmark, geode::Anchor::Center);
                checkmark->setColor(tm->getCheckboxCheckmarkColor().toCCColor3B());
            }
            box->setColor(tm->getCheckboxBackgroundColor().toCCColor3B());
            return box;
        }

        bool isChoiceLocked(int choice) const {
            for (auto* radioButton : m_radioButtons) {
                if (radioButton->getChoice() == choice && radioButton->isLocked()) return true;
            }
            return false;
        }

        void addRadioButton(RadioButtonComponent* radioButton, float width) {
            auto const tm = ThemeManager::get();
            constexpr float height = 28.f;

            auto node = cocos2d::CCMenu::create();
            node->setContentSize({ width, height });

            auto choice = radioButton->getChoice();
            // 0.7
            auto toggle = createToggler(
                createRadioButton(true), createRadioButton(false), [this, radioButton, choice](auto) {
                    radioButton->setValue(choice);
                    radioButton->triggerCallback(choice);

                    // Update all toggles
                    for (auto const& [t, c] : m_toggles) {
                        t->setEnabled(c != choice && !this->isChoiceLocked(c));
                        t->toggle(c == choice);
                    }
                }
            );
            toggle->setAnchorPoint({ 0.5, 0.5f });
            toggle->toggle(radioButton->getValue() == choice);
            node->addChildAtPosition(toggle, geode::Anchor::Left, { 15.f, 0.f });

            auto locked = radioButton->isLocked();
            if (locked) {
                toggle->setEnabled(false);
            }

            m_toggles.emplace_back(toggle, choice);

            auto labelWidth = width - 40.f;
            if (radioButton->hasKeybind()) {
                auto kbBtn = createModuleKeybindButton(
                    fmt::format("{}-{}", radioButton->getId(), choice),
                    radioButton->getTitle(),
                    0.32f
                );
                node->addChildAtPosition(kbBtn, geode::Anchor::Right, { -12.f, 0.f });
                labelWidth -= 22.f;
            }

            auto label = TranslatedLabel::create(radioButton->getTitle());
            label->setAnchorPoint({ 0, 0.5f });
            label->limitLabelWidth(labelWidth, 1.f, 0.25f);
            label->setColor((locked ? tm->getDisabledColor() : tm->getCheckboxForegroundColor()).toCCColor3B());
            node->addChildAtPosition(label, geode::Anchor::Left, { 30.f, 0.f });

            node->setID(fmt::format("option-{}"_spr, choice));
            this->addChild(node, 1, choice);
        }

        bool init(float width) {
            if (!CCNode::init()) return false;
            this->setID(fmt::format("radio-group-{}"_spr, m_radioButtons[0]->getId()));

            for (auto const& radioButton : m_radioButtons) {
                addRadioButton(radioButton, width / m_radioButtons.size() - 5.f);
            }

            this->setContentSize({ width, 28.f * m_radioButtons.size() });

            this->setLayout(
                geode::RowLayout::create()
                    ->setGap(0.f)
                    ->setAutoScale(false)
                    ->setAxisAlignment(geode::AxisAlignment::Between)
            );

            return true;
        }

        static RadioButtonsMenuNode* create(std::vector<RadioButtonComponent*> radioButtons, float width) {
            auto ret = new RadioButtonsMenuNode;
            ret->m_radioButtons = std::move(radioButtons);
            if (ret->init(width)) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }
    };
}
