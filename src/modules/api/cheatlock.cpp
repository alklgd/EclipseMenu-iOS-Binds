#include "cheatlock.hpp"

#include <modules/gui/components/float-toggle.hpp>
#include <modules/gui/components/radio.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/gui/gui.hpp>

namespace eclipse::api::cheatlock {
    struct DisabledCheat {
        gui::Component* component = nullptr;
        std::string key;
        matjson::Value previous;
    };

    static std::vector<geode::Mod*> s_lockers;
    static std::vector<DisabledCheat> s_disabledCheats;

    static bool isDisabled(gui::Component* component) {
        return std::ranges::any_of(s_disabledCheats, [&](DisabledCheat const& cheat) {
            return cheat.component == component;
        });
    }

    static bool canRestore(DisabledCheat const& entry) {
        if (entry.component->getType() != gui::ComponentType::RadioButton) return true;

        auto* radio = static_cast<gui::RadioButtonComponent*>(entry.component);
        return radio->getValue() == radio->getCheatFallback();
    }

    static void disable(gui::Component* component) {
        switch (component->getType()) {
            case gui::ComponentType::Toggle: {
                auto* toggle = static_cast<gui::ToggleComponent*>(component);
                if (!toggle->getValue()) return;

                s_disabledCheats.emplace_back(DisabledCheat{component, toggle->getId(), toggle->getValue()});
                toggle->setValue(false);
                toggle->triggerCallback(false);
                break;
            }
            case gui::ComponentType::FloatToggle: {
                auto* toggle = static_cast<gui::FloatToggleComponent*>(component);
                if (!toggle->getState()) return;

                s_disabledCheats.emplace_back(DisabledCheat{component, fmt::format("{}.toggle", toggle->getId()), toggle->getState()});
                toggle->setState(false);
                toggle->triggerCallback();
                break;
            }
            case gui::ComponentType::RadioButton: {
                auto* radio = static_cast<gui::RadioButtonComponent*>(component);
                if (!radio->getValue()) return;

                auto fallback = radio->getCheatFallback();
                s_disabledCheats.emplace_back(DisabledCheat{component, radio->getId(), radio->getChoice()});
                radio->setValue(fallback);
                radio->triggerCallback(fallback);
                break;
            }
            default: break;
        }
    }

    static void restore(DisabledCheat const& entry) {
        switch (entry.component->getType()) {
            case gui::ComponentType::Toggle: {
                auto* toggle = static_cast<gui::ToggleComponent*>(entry.component);
                toggle->setValue(true);
                toggle->triggerCallback(true);
                break;
            }
            case gui::ComponentType::FloatToggle: {
                auto* toggle = static_cast<gui::FloatToggleComponent*>(entry.component);
                toggle->setState(true);
                toggle->triggerCallback();
                break;
            }
            case gui::ComponentType::RadioButton: {
                auto* radio = static_cast<gui::RadioButtonComponent*>(entry.component);
                radio->setValue(radio->getChoice());
                radio->triggerCallback(radio->getChoice());
                break;
            }
            default: break;
        }
    }

    void lock(geode::Mod* mod) {
        auto it = std::ranges::find(s_lockers, mod);
        if (it != s_lockers.end()) return;

        bool wasLocked = isLocked();
        s_lockers.emplace_back(mod);
        if (wasLocked) return;

        for (auto& tab : gui::Engine::get().getTabs()) {
            for (auto& component : tab.getComponents()) {
                if (component->isCheat()) {
                    disable(component.get());
                }
            }
        }
    }

    void unlock(geode::Mod* mod) {
        auto it = std::ranges::find(s_lockers, mod);
        if (it == s_lockers.end()) return;

        s_lockers.erase(it);
        if (!s_lockers.empty()) return;

        auto disabled = std::exchange(s_disabledCheats, {});
        for (auto& entry : disabled) {
            if (canRestore(entry)) {
                restore(entry);
            }
        }
    }

    bool isLocked() {
        return !s_lockers.empty();
    }

    std::string getMessage() {
        if (s_lockers.empty()) return "";
        geode::utils::StringBuffer<> buf;

        size_t i = 0;
        for (auto locker : s_lockers) {
            if (i > 0) {
                if (i == s_lockers.size() - 1) {
                    buf.append(" and ");
                } else {
                    buf.append(", ");
                }
            }

            buf.append(locker->getName());
            i++;
        }

        return fmt::format("Cheats locked by {}", buf);
    }

    void enforce(gui::Component* component) {
        if (!isLocked()) return;
        if (!component->isCheat()) return;
        if (isDisabled(component)) return;

        disable(component);
    }

    void restoreSavedValues(matjson::Value& storage) {
        for (auto& entry : s_disabledCheats) {
            if (entry.component->isSaveDisabled()) continue;
            if (!canRestore(entry)) continue;

            storage.set(entry.key, entry.previous);
        }
    }
}