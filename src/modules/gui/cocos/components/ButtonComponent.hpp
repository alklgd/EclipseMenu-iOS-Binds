#pragma once
#include "BaseComponentNode.hpp"
#include "KeybindComponent.hpp"

#include <modules/gui/components/button.hpp>
#include <modules/gui/theming/manager.hpp>

namespace eclipse::gui::cocos {
    class ButtonComponentNode : public BaseComponentNode<ButtonComponentNode, cocos2d::CCMenu, ButtonComponent, float> {
    public:
        void toggled(CCObject*) {
            m_component->triggerCallback();
        }

        bool init(float width) {
            if (!CCMenu::init()) return false;
            auto const tm = ThemeManager::get();

            auto label = TranslatedLabel::create(m_component->getTitle());
            auto bg = geode::NineSlice::create("square.png", { 0.0f, 0.0f, 80.0f, 80.0f });
            if (!bg || !label) return false;

            bool hasKb = m_component->hasKeybind();
            float btnWidth = hasKb ? (width * 0.80f) : (width * 0.9f);

            bg->setContentSize({ btnWidth, 28.f });
            bg->setColor(tm->getButtonBackgroundColor().toCCColor3B());
            label->setColor(tm->getButtonForegroundColor().toCCColor3B());
            label->limitLabelWidth(btnWidth - 16.f, 1.f, 0.25f);
            bg->addChildAtPosition(label, geode::Anchor::Center);

            auto mainBtn = CCMenuItemSpriteExtra::create(
                bg, this, menu_selector(ButtonComponentNode::toggled)
            );
            mainBtn->m_scaleMultiplier = 1.08f;

            this->setContentSize({ width, 28.f });
            this->setID(fmt::format("button-{}"_spr, m_component->getId()));

            if (hasKb) {
                this->addChildAtPosition(mainBtn, geode::Anchor::Left, { btnWidth / 2.f + width * 0.05f, 0.f });
                auto kbBtn = createModuleKeybindButton(
                    fmt::format("button.{}", m_component->getTitle()),
                    m_component->getTitle(),
                    0.38f
                );
                this->addChildAtPosition(kbBtn, geode::Anchor::Right, { -width * 0.05f - 10.f, 0.f });
            } else {
                this->addChildAtPosition(mainBtn, geode::Anchor::Center);
            }

            return true;
        }
    };
}
