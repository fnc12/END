#include "views/object_picker.h"

#include "core/command_text.h"

#include <gtkmm/label.h>
#include <gtkmm/scrolledwindow.h>
#include <gtkmm/signallistitemfactory.h>

namespace end_editor::client {

    namespace {
        // "Name · Side": what the list shows and searches; the name is before the dash.
        constexpr std::string_view separator = "  ·  ";
    }

    ObjectPicker::ObjectPicker(EditorModel& editorModel) : editorModel(editorModel) {
        this->set_name("picker");
        this->names = Gtk::StringList::create({});
        this->filter = Gtk::StringFilter::create(
            Gtk::PropertyExpression<Glib::ustring>::create(Gtk::StringObject::get_type(), "string"));
        this->filter->set_ignore_case(true);
        this->filter->set_match_mode(Gtk::StringFilter::MatchMode::SUBSTRING);
        this->filtered = Gtk::FilterListModel::create(this->names, this->filter);
        this->selection = Gtk::SingleSelection::create(this->filtered);
        this->selection->set_autoselect(false);
        this->selection->set_can_unselect(true);
        auto factory = Gtk::SignalListItemFactory::create();
        factory->signal_setup().connect([](const Glib::RefPtr<Gtk::ListItem>& listItem) {
            auto* label = Gtk::make_managed<Gtk::Label>();
            label->set_xalign(0);
            listItem->set_child(*label);
        });
        factory->signal_bind().connect([](const Glib::RefPtr<Gtk::ListItem>& listItem) {
            auto* label = dynamic_cast<Gtk::Label*>(listItem->get_child());
            const auto stringObject = std::dynamic_pointer_cast<Gtk::StringObject>(listItem->get_item());
            if (label && stringObject) {
                label->set_text(stringObject->get_string());
            }
        });
        this->list.set_model(this->selection);
        this->list.set_factory(factory);
        this->list.set_single_click_activate(true);
        this->list.set_name("picker.list");
        this->list.signal_activate().connect(sigc::mem_fun(*this, &ObjectPicker::choose));
        this->search.set_placeholder_text("Name or side");
        this->search.set_name("picker.search");
        this->search.signal_search_changed().connect([this] {
            this->filter->set_search(this->search.get_text());
        });
        this->search.signal_activate().connect([this] {
            if (this->filtered->get_n_items() > 0) {
                this->choose(0);
            }
        });
        auto* scroll = Gtk::make_managed<Gtk::ScrolledWindow>();
        scroll->set_child(this->list);
        scroll->set_size_request(360, 420);
        this->box.set_margin(8);
        this->box.append(this->search);
        this->box.append(*scroll);
        this->set_child(this->box);
        this->signal_closed().connect([this] {
            // Closed by the user (Esc, a click outside): the right click waiting for an object is cancelled.
            if (!this->closing && this->editorModel.mapEditorRow.picker) {
                this->editorModel.send("placement.cancel");
            }
        });
    }

    Gtk::SearchEntry& ObjectPicker::searchEntry() {
        return this->search;
    }

    guint ObjectPicker::shownCount() const {
        return this->filtered->get_n_items();
    }

    void ObjectPicker::fill() {
        if (this->filledCount == this->editorModel.objects.size()) {
            return;
        }
        this->filledCount = this->editorModel.objects.size();
        std::vector<Glib::ustring> rows;
        rows.reserve(this->editorModel.objects.size());
        for (const auto& objectRow: this->editorModel.objects) {
            rows.emplace_back(objectRow.side.empty() ? objectRow.name
                                                     : objectRow.name + std::string(separator) + objectRow.side);
        }
        this->names->splice(0, this->names->get_n_items(), rows);
    }

    void ObjectPicker::choose(guint position) {
        const auto item = std::dynamic_pointer_cast<Gtk::StringObject>(this->filtered->get_object(position));
        if (!item) {
            return;
        }
        std::string text = item->get_string();
        const auto dash = text.find(separator);
        if (dash != std::string::npos) {
            text.resize(dash);
        }
        this->editorModel.send(CommandText("placement.template").argument(text).text());
    }

    void ObjectPicker::showOpen(bool open) {
        if (open == this->is_visible()) {
            return;
        }
        if (open) {
            this->fill();
            this->popup();
            this->search.grab_focus();
        } else {
            this->closing = true;
            this->popdown();
            this->closing = false;
        }
    }
}
