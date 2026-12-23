#pragma once

#include <string>

#include <matjson.hpp>

namespace eclipse::gui {
    class Component;
}

namespace eclipse::api::cheatlock {
    void lock(geode::Mod* mod);
    void unlock(geode::Mod* mod);

    [[nodiscard]] bool isLocked();
    [[nodiscard]] std::string getMessage();

    void enforce(gui::Component* component);

    void restoreSavedValues(matjson::Value& storage);
}