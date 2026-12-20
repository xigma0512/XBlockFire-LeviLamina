#pragma once

#include "xbf/api/Server.h"

#include "ll/api/form/SimpleForm.h"
#include "mc/world/actor/player/Player.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace xbf::game {

// ui/form/common/TabbedActionForm.ts
//
// The resource pack's server_form.json recognises two string markers: the form title starts with TITLE_MARKER and
// every tab-switch button starts with CATEGORY_MARKER (followed by one space and the tab label). They must stay
// byte-exact (the "custom" / "category" words are spelled out in colour codes).
inline constexpr char const* TABBED_FORM_TITLE_MARKER    = "§c§u§s§t§o§m§r";
inline constexpr char const* TABBED_FORM_CATEGORY_MARKER = "§c§a§t§e§g§o§r§y§8";

template <class TAction>
struct TabbedButton {
    std::string                text;
    std::string                iconPath; // empty = no icon
    TAction                    action;
    std::optional<std::string> value;
};

template <class TAction>
struct TabbedActionFormResult {
    bool                       canceled = true;
    std::string                tabId;
    std::optional<TAction>     action;
    std::optional<std::string> value;
};

template <class TAction>
class TabbedActionForm {
public:
    using Result   = TabbedActionFormResult<TAction>;
    // Runs inside the form response (the Player& is valid only for that call; re-resolve by id to defer).
    using Callback = std::function<void(Player&, Result const&)>;

    TabbedActionForm& title(std::string title) {
        mTitle = std::move(title);
        return *this;
    }
    TabbedActionForm& body(std::string body) {
        mBody = std::move(body);
        return *this;
    }
    // `body` (optional) replaces the form body while this tab is selected.
    TabbedActionForm& tab(std::string const& id, std::string const& label, std::string body = {}) {
        if (!findTab(id)) mTabs.push_back(Tab{id, label, std::move(body), {}});
        return *this;
    }
    
    TabbedActionForm& button(std::string const& tabId, TabbedButton<TAction> button) {
        if (auto* t = findTab(tabId)) t->buttons.push_back(std::move(button));
        return *this;
    }

    // `selectedTabId` empty = first tab.
    void show(Player& player, std::string const& selectedTabId, Callback callback) const {
        auto self = std::make_shared<TabbedActionForm>(*this);
        showImpl(std::move(self), player, selectedTabId, std::move(callback));
    }

private:
    struct Tab {
        std::string                       id;
        std::string                       label;
        std::string                       body;
        std::vector<TabbedButton<TAction>> buttons;
    };

    Tab* findTab(std::string const& id) {
        for (auto& t : mTabs)
            if (t.id == id) return &t;
        return nullptr;
    }

    static void showImpl(
        std::shared_ptr<TabbedActionForm const> self,
        Player&                                 player,
        std::string const&                      selectedTabId,
        Callback                                callback
    ) {
        if (self->mTabs.empty()) { // PORT-FIX: the original dereferences undefined here.
            Result r;
            r.canceled = true;
            callback(player, r);
            return;
        }

        std::size_t tabIdx = 0;
        for (std::size_t i = 0; i < self->mTabs.size(); ++i) {
            if (self->mTabs[i].id == selectedTabId) {
                tabIdx = i;
                break;
            }
        }
        Tab const& tab = self->mTabs[tabIdx];

        ll::form::SimpleForm form{
            std::string(TABBED_FORM_TITLE_MARKER) + self->mTitle,
            tab.body.empty() ? self->mBody : tab.body
        };
        for (auto const& b : tab.buttons) {
            if (b.iconPath.empty()) form.appendButton(b.text);
            else form.appendButton(b.text, b.iconPath, "path");
        }
        for (auto const& candidate : self->mTabs) {
            // The selected tab is highlighted (the marker's trailing §8 colours the other labels dark grey).
            bool selected = &candidate == &tab;
            form.appendButton(
                std::string(TABBED_FORM_CATEGORY_MARKER) + " " + (selected ? "§e" : "") + candidate.label
            );
        }

        form.sendTo(
            player,
            [self, tabIdx, callback](Player& p, int selection, ll::form::FormCancelReason) {
                Tab const& tab = self->mTabs[tabIdx];
                if (selection < 0) {
                    Result r;
                    r.canceled = true;
                    r.tabId    = tab.id;
                    callback(p, r);
                    return;
                }
                if ((std::size_t)selection >= tab.buttons.size()) {
                    std::size_t tabIndex = (std::size_t)selection - tab.buttons.size();
                    Tab const&  nextTab  = tabIndex < self->mTabs.size() ? self->mTabs[tabIndex] : tab;
                    showImpl(self, p, nextTab.id, callback);
                    return;
                }
                auto const& selected = tab.buttons[(std::size_t)selection];
                Result      r;
                r.canceled = false;
                r.tabId    = tab.id;
                r.action   = selected.action;
                r.value    = selected.value;
                callback(p, r);
            }
        );
    }

    std::vector<Tab> mTabs;
    std::string      mTitle;
    std::string      mBody;
};

} // namespace xbf::game
