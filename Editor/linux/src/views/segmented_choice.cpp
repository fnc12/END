#include "views/segmented_choice.h"

namespace end_editor::client {

    SegmentedChoice::SegmentedChoice(const std::vector<std::pair<std::string, std::string>>& segments,
                                     std::string_view selected,
                                     Chosen chosen) :
        Gtk::Box(Gtk::Orientation::HORIZONTAL), value(selected), chosen(std::move(chosen)) {
        this->add_css_class("linked");
        Gtk::ToggleButton* first = nullptr;
        for (const auto& [label, segmentValue]: segments) {
            auto* button = Gtk::make_managed<Gtk::ToggleButton>(label);
            if (first == nullptr) {
                first = button;
            } else {
                button->set_group(*first);
            }
            button->set_active(segmentValue == selected);
            button->signal_toggled().connect([this, button, segmentValue] {
                if (this->selecting || !button->get_active()) {
                    return;
                }
                this->value = segmentValue;
                if (this->chosen) {
                    this->chosen(segmentValue);
                }
            });
            this->append(*button);
            this->buttons.emplace_back(segmentValue, button);
        }
    }

    void SegmentedChoice::select(std::string_view selected) {
        this->selecting = true;
        this->value = selected;
        bool any = false;
        for (auto& [segmentValue, button]: this->buttons) {
            const bool active = segmentValue == selected;
            any = any || active;
            if (active) {
                button->set_active(true);
            }
        }
        if (!any) {
            // No segment of that value: none shown chosen (a grouped toggle cannot be unset directly).
            for (auto& [segmentValue, button]: this->buttons) {
                button->unset_group();
                button->set_active(false);
            }
            for (std::size_t index = 1; index < this->buttons.size(); ++index) {
                this->buttons.at(index).second->set_group(*this->buttons.front().second);
            }
        }
        this->selecting = false;
    }

    const std::string& SegmentedChoice::selected() const {
        return this->value;
    }

    Gtk::ToggleButton* SegmentedChoice::button(std::string_view segmentValue) {
        for (auto& [candidate, button]: this->buttons) {
            if (candidate == segmentValue) {
                return button;
            }
        }
        return nullptr;
    }
}
