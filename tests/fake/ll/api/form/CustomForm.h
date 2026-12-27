#pragma once

// Found before the one of LeviLamina: the form is left in fake::Actor::form for the test, which answers it.

#include "FakeForm.h"

namespace ll::form {

class CustomForm {
    fake::Form form;

public:
    using Callback = std::function<void(Player&, CustomFormResult const&, FormCancelReason)>;

    explicit CustomForm(std::string const& title) { form.title = title; }
    CustomForm& setSubmitButton(std::string const&) { return *this; }
    CustomForm& appendLabel(std::string const& text) {
        form.content += text;
        return *this;
    }
    CustomForm& appendToggle(std::string const& name, std::string const& text, bool value) {
        form.fields.push_back({name, text, 0, 1, 1, (double)value});
        return *this;
    }
    CustomForm& appendSlider(std::string const& name, std::string const& text, double min, double max, double step, double value) {
        form.fields.push_back({name, text, min, max, step, value});
        return *this;
    }
    CustomForm& sendTo(Player& player, Callback callback) {
        form.onValues         = std::move(callback);
        fake::of(player).form = std::make_shared<fake::Form>(form);
        return *this;
    }
};

} // namespace ll::form
