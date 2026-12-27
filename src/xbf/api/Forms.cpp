#include "xbf/api/Forms.h"

#include "xbf/api/Events.h"

#include "ll/api/form/FormBase.h"

namespace xbf {

void prepareForms() {
    // Once only: the hook stays when the plugin is disabled and enabled again.
    static SubscriptionId waiting = events::playerJoin().subscribe([](Player& player) {
        events::playerJoin().unsubscribe(waiting);
        // An update of a form that was never sent: LeviLamina does not keep it. The packet is meant for the page
        // of a server in the settings of the client, and this one is empty.
        ll::form::Form::sendRawUpdate(player, "{}");
    });
}

} // namespace xbf
