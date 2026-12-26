#include "views/choice_drop_down.h"

namespace end_editor::client {

    ChoiceDropDown::ChoiceDropDown(const std::vector<std::pair<std::string, std::string>>& choices,
                                   std::string_view selected,
                                   Chosen chosen) : chosen(std::move(chosen)) {
        this->setChoices(choices, selected);
        this->property_selected().signal_changed().connect([this] {
            if (this->selecting || !this->chosen) {
                return;
            }
            const auto index = this->get_selected();
            if (index < this->values.size()) {
                this->chosen(this->values.at(index));
            }
        });
    }

    void ChoiceDropDown::setChoices(const std::vector<std::pair<std::string, std::string>>& choices,
                                    std::string_view selected) {
        this->selecting = true;
        auto labels = Gtk::StringList::create({});
        this->values.clear();
        for (const auto& [label, value]: choices) {
            labels->append(label);
            this->values.push_back(value);
        }
        this->set_model(labels);
        this->select(selected);
        this->selecting = false;
    }

    void ChoiceDropDown::select(std::string_view value) {
        this->selecting = true;
        guint index = GTK_INVALID_LIST_POSITION;
        for (std::size_t at = 0; at < this->values.size(); ++at) {
            if (this->values.at(at) == value) {
                index = guint(at);
                break;
            }
        }
        this->set_selected(index);
        this->selecting = false;
    }

    std::string ChoiceDropDown::selectedValue() const {
        const auto index = this->get_selected();
        if (index < this->values.size()) {
            return this->values.at(index);
        }
        return "";
    }
}
