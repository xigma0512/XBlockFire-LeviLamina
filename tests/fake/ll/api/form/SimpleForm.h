#pragma once

// Found before the one of LeviLamina: the form is left in fake::Actor::form for the test, which answers it.

#include "FakeForm.h"

namespace ll::form {

class SimpleForm {
    fake::Form form;

public:
    using Callback = std::function<void(Player&, int, FormCancelReason)>;

    explicit SimpleForm(std::string const& title, std::string const& content = {}) {
        form.title   = title;
        form.content = content;
    }
    SimpleForm& appendButton(std::string const& text) {
        form.buttons.push_back(text);
        return *this;
    }
    SimpleForm& appendButton(std::string const& text, std::string const&, std::string const&) { return appendButton(text); }
    SimpleForm& sendTo(Player& player, Callback callback) {
        form.onButton         = std::move(callback);
        fake::of(player).form = std::make_shared<fake::Form>(form);
        return *this;
    }
};

} // namespace ll::form
