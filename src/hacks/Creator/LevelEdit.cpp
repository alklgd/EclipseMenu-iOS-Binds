#include <modules/config/config.hpp>
#include <modules/gui/gui.hpp>
#include <modules/gui/components/toggle.hpp>
#include <modules/hack/hack.hpp>

#include <utility>

#include <Geode/modify/EditorPauseLayer.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/LevelTools.hpp>
#include <Geode/modify/PauseLayer.hpp>

namespace eclipse::hacks::Creator {
    class $hack(LevelEdit) {
        void init() override {
            auto tab = gui::MenuTab::find("tab.creator");
            tab->addToggle("creator.leveledit")->handleKeybinds()->setDescription();
        }

        [[nodiscard]] const char* getId() const override { return "Level Edit"; }
    };

    REGISTER_HACK(LevelEdit)

    class $modify(LevelEditPLHook, PauseLayer) {
        ALL_DELEGATES_AND_FIRST_PRIO("creator.leveledit")

        void customSetup() override {
            auto level = utils::get<PlayLayer>()->m_level;
            auto levelType = level->m_levelType;

            PauseLayer::customSetup();

            if (level->m_levelType != GJLevelType::Editor) {
                static auto hasNodeIDs = geode::Loader::get()->getLoadedMod("geode.node-ids");

                auto spr = cocos2d::CCSprite::createWithSpriteFrameName("GJ_editBtn_001.png");
                spr->setScale(0.788f);

                auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(PauseLayer::onTryEdit));

                btn->setID("edit-button");

                if (hasNodeIDs) {
                    if (auto menu = m_mainLayer->getChildByID("center-button-menu")) {
                        menu->insertBefore(btn, menu->getChildByType());
                        menu->updateLayout();
                    }
                } else {
                    if (auto menu = m_mainLayer->getChildByType<cocos2d::CCMenu>(0)) {
                        auto arr = cocos2d::CCArray::create();
                        arr->addObject(btn);

                        for (auto child : menu->getChildrenExt()) {
                            // yes.
                            if (child->getTag() == -1 && child->getContentWidth() > 50.f) {
                                arr->addObject(child);
                            }
                        }

                        menu->addChild(btn);
                        GameToolbox::alignItemsHorisontally(arr, 10.f, {}, false);
                    }
                }
            }
        }

        void onTryEdit(cocos2d::CCObject* sender) {
            auto level = utils::get<PlayLayer>()->m_level;
            auto levelType = level->m_levelType;

            level->m_levelType = GJLevelType::Editor;
            PauseLayer::onEdit(sender);
            level->m_levelType = levelType;
        }
    };

    // 2.207 added "read-only" mode into editor
    // we want to disable it
    #if GEODE_COMP_GD_VERSION > 22070
    class $modify(LevelEditEUIHook, EditorUI) {
        ALL_DELEGATES_AND_SAFE_PRIO("creator.leveledit")

        void onSettings(CCObject* sender) {
            auto level = this->m_editorLayer->m_level;
            auto levelType = level->m_levelType;
            level->m_levelType = GJLevelType::Editor;
            EditorUI::onSettings(sender);
            level->m_levelType = levelType;
        }
    };

    class $modify(LevelEditEPLHook, EditorPauseLayer) {
        ALL_DELEGATES_AND_SAFE_PRIO("creator.leveledit")

        void customSetup() override {
            auto level = this->m_editorLayer->m_level;
            auto levelType = level->m_levelType;
            level->m_levelType = GJLevelType::Editor;
            EditorPauseLayer::customSetup();
            level->m_levelType = levelType;
        }
    };
    #endif

    // due to some mysterious reason, this will crash in Debug mode
    #ifdef NDEBUG
    class $modify(LevelEditLTHook, LevelTools) {
        ENABLE_SAFE_HOOKS_ALL()

        static bool verifyLevelIntegrity(std::string levelString, int levelID) {
            if (LevelTools::verifyLevelIntegrity(std::move(levelString), levelID))
                return true;

            return config::get<bool>("creator.leveledit", false);
        }
    };
    #endif
}
