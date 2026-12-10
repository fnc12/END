#include "views/triggers_panel.h"

#include "views/trigger_section_icon.h"

#include "core/command_text.h"
#include "views/choice_drop_down.h"
#include "views/commit_entry.h"
#include "views/help_mark.h"
#include "views/segmented_choice.h"

#include <gdkmm/contentprovider.h>
#include <glibmm/markup.h>
#include <gtkmm/button.h>
#include <gtkmm/checkbutton.h>
#include <gtkmm/dragsource.h>
#include <gtkmm/droptarget.h>
#include <gtkmm/gestureclick.h>
#include <glibmm/main.h>
#include <gtkmm/popover.h>

#include <algorithm>
#include <functional>
#include <tuple>

namespace end_editor::client {

    namespace {
        // A comment's line breaks shown on one line, and back.
        std::string oneLine(std::string text, std::string_view from, std::string_view to) {
            std::size_t at = 0;
            while ((at = text.find(from, at)) != std::string::npos) {
                text.replace(at, from.size(), to);
                at += to.size();
            }
            return text;
        }

        Gtk::Label& label(std::string_view text, std::initializer_list<const char*> classes = {}) {
            auto* made = Gtk::make_managed<Gtk::Label>(std::string(text));
            made->set_xalign(0);
            for (const auto* name: classes) {
                made->add_css_class(name);
            }
            return *made;
        }

        // The red text and the link color of the lines' markup.
        constexpr auto errorColor = "#E01B24";
        constexpr auto purpleColor = "#9E52F2";
    }

    TriggersPanel::TriggersPanel(EditorModel& editorModel) :
        Gtk::Paned(Gtk::Orientation::HORIZONTAL), editorModel(editorModel) {
        this->set_name("triggers.panel");
        this->left.set_margin(6);
        auto* buttons = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 4);
        auto* newCategory = Gtk::make_managed<Gtk::Button>("New Category…");
        newCategory->set_name("triggers.newCategory");
        newCategory->signal_clicked().connect([this] {
            this->open(this->nameDialog,
                       this->window(),
                       "New category",
                       "triggers.newCategoryName",
                       std::nullopt,
                       [this](std::string_view name, std::string_view) {
                           this->editorModel.send(CommandText("triggers.category.add").argument(name).text());
                       });
        });
        auto* newTrigger = Gtk::make_managed<Gtk::Button>("New Trigger…");
        newTrigger->set_name("triggers.newTrigger");
        newTrigger->signal_clicked().connect([this] {
            std::vector<std::string> categories;
            for (const auto& category: this->editorModel.mapTriggers.categories) {
                categories.push_back(category.name);
            }
            this->open(this->nameDialog,
                       this->window(),
                       "New trigger",
                       "triggers.newTriggerName",
                       std::move(categories),
                       [this](std::string_view name, std::string_view category) {
                           this->selectedName = name;
                           this->editorModel.send(CommandText("triggers.add").argument(category).argument(name).text());
                       });
        });
        auto* variables = Gtk::make_managed<Gtk::Button>("Variables…");
        variables->set_name("triggers.variables");
        variables->signal_clicked().connect([this] {
            this->open(this->variablesDialog, this->window(), this->editorModel);
        });
        buttons->append(*newCategory);
        buttons->append(*newTrigger);
        buttons->append(*variables);
        this->left.append(*buttons);
        this->counts.set_name("triggers.counts");
        this->counts.set_xalign(0);
        this->left.append(this->counts);
        this->left.append(this->runErrors);
        this->rows.set_name("triggers.tree");
        this->rows.signal_row_selected().connect([this](Gtk::ListBoxRow* row) {
            if (this->filling || row == nullptr) {
                return;
            }
            const std::string name = row->get_name();
            constexpr std::string_view prefix = "triggers.tree.";
            if (!name.starts_with(prefix) || name.substr(prefix.size()) == this->selectedName) {
                return;
            }
            this->selectedName = name.substr(prefix.size());
            this->textShown = false;
            this->focusedLine.clear();
            this->fillDetail();
        });
        this->treeScroll.set_child(this->rows);
        this->treeScroll.set_vexpand(true);
        this->left.append(this->treeScroll);
        this->left.set_size_request(300, -1);
        this->set_start_child(this->left);
        this->set_resize_start_child(false);
        this->set_shrink_start_child(false);
        this->detail.set_margin(12);
        this->detailScroll.set_child(this->detail);
        this->detailScroll.set_hexpand(true);
        this->set_end_child(this->detailScroll);
        this->set_position(300);
        this->refresh();
    }

    Gtk::Window& TriggersPanel::window() {
        return *dynamic_cast<Gtk::Window*>(this->get_root());
    }

    const std::string& TriggersPanel::selectedTrigger() const {
        return this->selectedName;
    }

    void TriggersPanel::select(std::string_view triggerName) {
        this->selectedName = triggerName;
        this->focusedLine.clear();
        this->refresh();
    }

    void TriggersPanel::showText(bool text) {
        this->textShown = text;
        this->fillDetail();
    }

    Gtk::ListBox& TriggersPanel::tree() {
        return this->rows;
    }

    const MapTriggerRow* TriggersPanel::selected() const {
        for (const auto& trigger: this->editorModel.mapTriggers.triggers) {
            if (trigger.name == this->selectedName) {
                return &trigger;
            }
        }
        return nullptr;
    }

    void TriggersPanel::refresh() {
        const auto& triggers = this->editorModel.mapTriggers;
        this->counts.set_text("triggers: " + std::to_string(triggers.triggers.size()) +
                              ", variables: " + std::to_string(triggers.variables.size()) +
                              ", errors: " + std::to_string(triggers.errorTotal));
        this->counts.remove_css_class("error");
        this->counts.remove_css_class("dim-label");
        this->counts.add_css_class(triggers.errorTotal > 0 ? "error" : "dim-label");
        this->fillRunErrors();
        this->fillTree();
        this->fillDetail();
    }

    void TriggersPanel::fillRunErrors() {
        while (auto* child = this->runErrors.get_first_child()) {
            this->runErrors.remove(*child);
        }
        const auto& runErrorRows = this->editorModel.mapTriggers.runErrors;
        if (runErrorRows.empty()) {
            return;
        }
        const auto count = runErrorRows.size();
        auto& title = label("Last test play: " + std::to_string(count) + " runtime error" + (count == 1 ? "" : "s"),
                            {"error", "heading"});
        title.set_name("triggers.runErrors");
        this->runErrors.append(title);
        auto* list = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 0);
        for (std::size_t index = 0; index < count; ++index) {
            const auto& runError = runErrorRows.at(index);
            const std::string subject = runError.subject.empty() ? "Start values" : runError.subject;
            auto& text = label(subject + ", " + runError.linePath + ", frame " + std::to_string(runError.frame) + ": " +
                                   runError.message,
                               {"error", "caption"});
            text.set_wrap(true);
            auto* entry = Gtk::make_managed<Gtk::Button>();
            entry->set_child(text);
            entry->add_css_class("flat");
            entry->set_name("triggers.runError." + std::to_string(index));
            entry->set_tooltip_text(runError.triggerId == 0 && !runError.triggerName.empty()
                                        ? "This map has no trigger " + runError.triggerName + " any more"
                                        : std::string("Show the line"));
            const auto triggerName = runError.triggerName;
            const auto triggerId = runError.triggerId;
            const auto linePath = runError.linePath;
            entry->signal_clicked().connect([this, triggerName, triggerId, linePath] {
                if (triggerName.empty()) {
                    // A start value's error: the variables.
                    this->open(this->variablesDialog, this->window(), this->editorModel);
                    return;
                }
                if (triggerId == 0) {
                    return;
                }
                this->selectedName = triggerName;
                this->textShown = false;
                this->focusedLine = linePath;
                this->refresh();
            });
            list->append(*entry);
        }
        auto* scroll = Gtk::make_managed<Gtk::ScrolledWindow>();
        scroll->set_child(*list);
        scroll->set_max_content_height(120);
        scroll->set_propagate_natural_height(true);
        this->runErrors.append(*scroll);
    }

    void TriggersPanel::fillTree() {
        this->filling = true;
        while (auto* child = this->rows.get_first_child()) {
            this->rows.remove(*child);
        }
        const auto& triggers = this->editorModel.mapTriggers;
        const auto addTrigger = [this](const MapTriggerRow& trigger, int depth) {
            auto* line = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 4);
            line->set_margin_start(depth * 18);
            // Its place in the run order (one list for the map; categories do not change it).
            auto& order = label(std::to_string(trigger.position + 1) + ".", {"dim-label", "caption"});
            order.set_tooltip_text("Runs " + std::to_string(trigger.position + 1) + " in the map's run order");
            line->append(order);
            std::string markup = "⚡ " + Glib::Markup::escape_text(trigger.name);
            if (!trigger.enabled) {
                markup = "<s>" + markup + "</s>";
            }
            if (trigger.purple) {
                markup = std::string("<span foreground=\"") + purpleColor + "\">" + markup + "</span>";
            }
            auto* name = Gtk::make_managed<Gtk::Label>();
            name->set_markup(markup);
            name->set_xalign(0);
            name->set_ellipsize(Pango::EllipsizeMode::END);
            line->append(*name);
            if (trigger.errorCount > 0) {
                line->append(label("errors: " + std::to_string(trigger.errorCount), {"error", "caption"}));
            }
            if (trigger.failed) {
                auto& failed = label("⚠ failed in test play", {"error", "caption"});
                failed.set_name("triggers.failed." + trigger.name);
                line->append(failed);
            }
            auto* row = Gtk::make_managed<Gtk::ListBoxRow>();
            row->set_child(*line);
            row->set_name("triggers.tree." + trigger.name);
            this->rows.append(*row);
            if (trigger.name == this->selectedName) {
                this->rows.select_row(*row);
            }
        };
        for (const auto& trigger: triggers.triggers) {
            if (trigger.category.empty()) {
                addTrigger(trigger, 0);
            }
        }
        for (const auto& category: triggers.categories) {
            auto* folder = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 4);
            const bool collapsed = this->collapsedCategories.contains(category.name);
            std::size_t count = 0;
            for (const auto& trigger: triggers.triggers) {
                if (trigger.category == category.name) {
                    ++count;
                }
            }
            auto& name =
                label((collapsed ? "▸ " : "▾ ") + category.name + (collapsed ? " (" + std::to_string(count) + ")" : ""),
                      {"heading"});
            if (category.purple) {
                name.add_css_class("changed-in-session");
            }
            folder->append(name);
            auto* row = Gtk::make_managed<Gtk::ListBoxRow>();
            row->set_child(*folder);
            row->set_name("triggers.category." + category.name);
            row->set_selectable(false);
            row->set_activatable(false);
            // Its menu (a right click): Delete Category.
            auto* menu = Gtk::make_managed<Gtk::Popover>();
            auto* remove = Gtk::make_managed<Gtk::Button>("Delete Category");
            remove->add_css_class("flat");
            const std::string categoryName = category.name;
            remove->signal_clicked().connect([this, categoryName, menu] {
                menu->popdown();
                this->editorModel.send(CommandText("triggers.category.delete").argument(categoryName).text());
            });
            menu->set_child(*remove);
            menu->set_parent(*folder);
            auto click = Gtk::GestureClick::create();
            click->set_button(GDK_BUTTON_SECONDARY);
            click->signal_pressed().connect([menu](int, double, double) {
                menu->popup();
            });
            folder->add_controller(click);
            // A click on it folds or unfolds it.
            auto fold = Gtk::GestureClick::create();
            fold->set_button(GDK_BUTTON_PRIMARY);
            fold->signal_released().connect([this, categoryName](int, double, double) {
                Glib::signal_idle().connect_once([this, categoryName] {
                    this->toggleCategory(categoryName);
                });
            });
            folder->add_controller(fold);
            folder->set_tooltip_text(collapsed ? "Click to show its triggers" : "Click to fold it");
            this->rows.append(*row);
            for (const auto& trigger: triggers.triggers) {
                if (!collapsed && trigger.category == category.name) {
                    addTrigger(trigger, 1);
                }
            }
        }
        this->filling = false;
    }

    void TriggersPanel::toggleCategory(std::string_view categoryName) {
        const auto found = this->collapsedCategories.find(categoryName);
        if (found == this->collapsedCategories.end()) {
            this->collapsedCategories.emplace(categoryName);
        } else {
            this->collapsedCategories.erase(found);
        }
        this->fillTree();
    }

    bool TriggersPanel::categoryCollapsed(std::string_view categoryName) const {
        return this->collapsedCategories.contains(categoryName);
    }

    ArgumentDialog* TriggersPanel::argumentDialogShown() {
        return this->argumentDialog && this->argumentDialog->get_visible() ? &*this->argumentDialog : nullptr;
    }

    NewLineDialog* TriggersPanel::newLineDialogShown() {
        return this->newLineDialog && this->newLineDialog->get_visible() ? &*this->newLineDialog : nullptr;
    }

    VariablesDialog* TriggersPanel::variablesDialogShown() {
        return this->variablesDialog && this->variablesDialog->get_visible() ? &*this->variablesDialog : nullptr;
    }

    void TriggersPanel::fillDetail() {
        while (auto* child = this->detail.get_first_child()) {
            this->detail.remove(*child);
        }
        this->textView = nullptr;
        this->highlighter.reset();
        const auto* found = this->selected();
        if (found == nullptr) {
            auto& none = label(this->editorModel.mapTriggers.triggers.empty()
                                   ? "This map has no triggers yet: New Trigger… adds one."
                                   : "Choose a trigger",
                               {"dim-label", "title-4"});
            this->detail.append(none);
            return;
        }
        const auto trigger = *found;
        const auto& triggers = this->editorModel.mapTriggers;
        auto* top = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
        auto* name =
            Gtk::make_managed<CommitEntry>(trigger.name, [this, oldName = trigger.name](std::string_view fresh) {
                if (fresh.empty() || fresh == oldName) {
                    return;
                }
                this->selectedName = fresh;
                this->editorModel.send(CommandText("triggers.rename").argument(oldName).argument(fresh).text());
            });
        name->set_name("trigger.name");
        name->set_width_chars(28);
        name->add_css_class("title-4");
        if (trigger.purple) {
            name->add_css_class("changed-in-session");
        }
        top->append(*name);
        top->append(label("Category", {"dim-label"}));
        std::vector<std::pair<std::string, std::string>> categories{{"(none)", ""}};
        for (const auto& category: triggers.categories) {
            categories.emplace_back(category.name, category.name);
        }
        auto* category = Gtk::make_managed<ChoiceDropDown>(
            categories,
            trigger.category,
            [this, triggerName = trigger.name](std::string_view chosen) {
                this->editorModel.send(
                    CommandText("triggers.move").argument(triggerName).argument(chosen).raw("1000000").text());
            });
        category->set_name("trigger.category");
        top->append(*category);
        auto* remove = Gtk::make_managed<Gtk::Button>("Delete");
        remove->set_name("trigger.delete");
        remove->add_css_class("destructive-action");
        remove->signal_clicked().connect([this, triggerName = trigger.name] {
            this->editorModel.send(CommandText("triggers.delete").argument(triggerName).text());
        });
        top->append(*remove);
        this->detail.append(*top);

        const auto count = triggers.triggers.size();
        auto* order = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        auto& orderText = label("Run order: " + std::to_string(trigger.position + 1) + " of " + std::to_string(count));
        orderText.set_name("trigger.runOrder");
        order->append(orderText);
        auto* earlier = Gtk::make_managed<Gtk::Button>("Earlier");
        earlier->set_name("trigger.runEarlier");
        earlier->set_sensitive(trigger.position > 0);
        earlier->signal_clicked().connect([this, triggerName = trigger.name, position = trigger.position] {
            this->editorModel.send(
                CommandText("triggers.run_order").argument(triggerName).integer(position - 1).text());
        });
        auto* later = Gtk::make_managed<Gtk::Button>("Later");
        later->set_name("trigger.runLater");
        later->set_sensitive(std::size_t(trigger.position + 1) < count);
        later->signal_clicked().connect([this, triggerName = trigger.name, position = trigger.position] {
            this->editorModel.send(
                CommandText("triggers.run_order").argument(triggerName).integer(position + 1).text());
        });
        order->append(*earlier);
        order->append(*later);
        if (const auto* term = this->editorModel.editorTerm("run_order")) {
            order->append(*Gtk::make_managed<HelpMark>(term->title, term->help));
        }
        this->detail.append(*order);

        auto* flags = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 10);
        auto* enabled = Gtk::make_managed<Gtk::CheckButton>("Enabled");
        enabled->set_active(trigger.enabled);
        enabled->set_name("trigger.enabled");
        enabled->signal_toggled().connect(
            [this, enabled, triggerName = trigger.name, initiallyOn = trigger.initiallyOn] {
                this->editorModel.send(CommandText("triggers.flags")
                                           .argument(triggerName)
                                           .raw(enabled->get_active() ? "1" : "0")
                                           .raw(initiallyOn ? "1" : "0")
                                           .text());
            });
        auto* initially = Gtk::make_managed<Gtk::CheckButton>("Initially on");
        initially->set_active(trigger.initiallyOn);
        initially->set_name("trigger.initiallyOn");
        initially->signal_toggled().connect([this, initially, triggerName = trigger.name, isEnabled = trigger.enabled] {
            this->editorModel.send(CommandText("triggers.flags")
                                       .argument(triggerName)
                                       .raw(isEnabled ? "1" : "0")
                                       .raw(initially->get_active() ? "1" : "0")
                                       .text());
        });
        flags->append(*enabled);
        flags->append(*initially);
        auto* view = Gtk::make_managed<SegmentedChoice>(
            std::vector<std::pair<std::string, std::string>>{{"Lines", "lines"}, {"Text", "text"}},
            this->textShown ? "text" : "lines",
            [this](std::string_view chosen) {
                // After this click's handler: the segment's own widget is rebuilt.
                Glib::signal_idle().connect_once([this, text = chosen == "text"] {
                    this->showText(text);
                });
            });
        view->set_name("trigger.view");
        view->set_margin_start(30);
        flags->append(*view);
        this->detail.append(*flags);

        auto* commentRow = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
        commentRow->append(label("Comment", {"dim-label"}));
        auto* comment = Gtk::make_managed<CommitEntry>(oneLine(trigger.comment, "\n", " / "),
                                                       [this, triggerName = trigger.name](std::string_view text) {
                                                           this->editorModel.send(
                                                               CommandText("triggers.comment")
                                                                   .argument(triggerName)
                                                                   .argument(oneLine(std::string(text), " / ", "\n"))
                                                                   .text());
                                                       });
        comment->set_name("trigger.comment");
        comment->set_hexpand(true);
        commentRow->append(*comment);
        this->detail.append(*commentRow);
        if (this->textShown) {
            this->fillText(trigger);
        } else {
            this->fillLines(trigger);
        }
    }

    void TriggersPanel::fillLines(const MapTriggerRow& trigger) {
        for (const auto& line: this->editorModel.mapTriggers.lines) {
            if (line.mapTriggerLineRow.triggerId == trigger.id) {
                this->detail.append(this->lineRow(trigger, line));
            }
        }
    }

    Gtk::Widget& TriggersPanel::lineRow(const MapTriggerRow& trigger, const MapTriggerLine& line) {
        const auto& row = line.mapTriggerLineRow;
        auto* frame = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 0);
        frame->set_margin_start(row.depth * 22 + (line.isHeader() ? 0 : 12));
        frame->set_margin_top(row.kind == "section" ? 8 : 1);
        const std::string triggerName = trigger.name;
        // A line dragged by its handle goes after the row it is dropped on (onto a header: to the start of its list).
        auto drop = Gtk::DropTarget::create(Glib::Value<Glib::ustring>::value_type(), Gdk::DragAction::MOVE);
        drop->signal_drop().connect(
            [this, triggerName, dropPath = row.dropPath, path = row.path](const Glib::ValueBase& value,
                                                                          double,
                                                                          double) {
                Glib::Value<Glib::ustring> dragged;
                dragged.init(value.gobj());
                const std::string from = dragged.get();
                if (from.empty() || from == path) {
                    return false;
                }
                this->editorModel.send(
                    CommandText("triggers.line.move").argument(triggerName).argument(from).argument(dropPath).text());
                return true;
            },
            false);
        frame->add_controller(drop);
        if (line.isHeader()) {
            auto* header = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
            if (row.kind == "section" && !triggerSectionIcon(row.section).empty()) {
                auto& icon = label(std::string(triggerSectionIcon(row.section)), {"title-4"});
                header->append(icon);
            }
            auto& title = label(row.phrase, {"heading"});
            if (row.kind == "section") {
                title.add_css_class("title-4");
            }
            title.set_name("trigger.header." + row.path + "." + row.kind);
            header->append(title);
            auto* add = Gtk::make_managed<Gtk::Button>("+");
            add->add_css_class("flat");
            add->set_name("trigger.add." + row.addPath);
            add->set_tooltip_text("A new line here");
            add->signal_clicked().connect([this, triggerName, section = row.section, addPath = row.addPath] {
                this->open(this->newLineDialog,
                           this->window(),
                           this->editorModel,
                           triggerName,
                           section,
                           addPath,
                           std::nullopt);
            });
            header->append(*add);
            frame->append(*header);
            return *frame;
        }
        auto* top = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 4);
        auto* handle = Gtk::make_managed<Gtk::Label>("≡");
        handle->add_css_class("dim-label");
        handle->set_name("trigger.handle." + row.path);
        handle->set_tooltip_text("Drag onto another line to move it there");
        auto source = Gtk::DragSource::create();
        source->set_actions(Gdk::DragAction::MOVE);
        source->signal_prepare().connect(
            [path = row.path](double, double) {
                Glib::Value<Glib::ustring> value;
                value.init(Glib::Value<Glib::ustring>::value_type());
                value.set(path);
                return Gdk::ContentProvider::create(value);
            },
            false);
        handle->add_controller(source);
        top->append(*handle);
        // The phrase with its arguments as links; red where the checker has an error or the last test play failed.
        const bool red = !row.error.empty() || !row.runError.empty();
        std::string markup;
        for (const auto& part: line.parts) {
            const std::string text = Glib::Markup::escape_text(part.text);
            if (part.path.empty() || !row.enabled) {
                markup += red ? std::string("<span foreground=\"") + errorColor + "\">" + text + "</span>"
                              : std::string(text);
                continue;
            }
            const std::string linkText =
                red ? std::string("<span foreground=\"") + errorColor + "\">" + text + "</span>" : std::string(text);
            markup += "<a href=\"" + Glib::Markup::escape_text(part.path) + "\" title=\"" +
                      Glib::Markup::escape_text(part.valueType + ": " + part.textForm) + "\">" + linkText + "</a>";
        }
        auto* phrase = Gtk::make_managed<Gtk::Label>();
        phrase->set_markup(markup.empty() ? Glib::Markup::escape_text(row.phrase) : Glib::ustring(markup));
        phrase->set_wrap(true);
        phrase->set_xalign(0);
        phrase->set_hexpand(true);
        phrase->set_name("trigger.line." + row.path);
        phrase->set_tooltip_text(row.text);
        const auto parts = line.parts;
        phrase->signal_activate_link().connect(
            [this, triggerName, parts](const Glib::ustring& uri) {
                for (const auto& part: parts) {
                    if (part.path == std::string(uri)) {
                        this->open(this->argumentDialog, this->window(), this->editorModel, triggerName, part);
                        return true;
                    }
                }
                return true;
            },
            false);
        top->append(*phrase);
        if (!row.help.empty()) {
            top->append(*Gtk::make_managed<HelpMark>(row.phrase, row.help));
        }
        frame->append(*top);
        if (!row.error.empty()) {
            auto& error = label("    " + row.error, {"error", "caption"});
            error.set_wrap(true);
            frame->append(error);
        }
        if (!row.runError.empty()) {
            auto& error = label("    ⚠ Test play: " + row.runError, {"error", "caption"});
            error.set_name("trigger.runError." + row.path);
            error.set_wrap(true);
            frame->append(error);
        }
        frame->set_opacity(row.enabled ? 1 : 0.45);
        if (!this->focusedLine.empty() && row.path == this->focusedLine) {
            frame->add_css_class("focused-line");
        }
        // A click marks the line; a right click opens its menu.
        auto menu = Gtk::make_managed<Gtk::Popover>();
        auto* items = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 0);
        const auto item = [items, menu](const char* title, std::function<void()> action) {
            auto* button = Gtk::make_managed<Gtk::Button>(title);
            button->add_css_class("flat");
            button->signal_clicked().connect([menu, action = std::move(action)] {
                menu->popdown();
                action();
            });
            items->append(*button);
        };
        item("Edit Line…", [this, triggerName, line] {
            this->open(this->newLineDialog,
                       this->window(),
                       this->editorModel,
                       triggerName,
                       line.mapTriggerLineRow.section,
                       line.mapTriggerLineRow.path,
                       std::optional<MapTriggerLine>(line));
        });
        if ((row.kind != "if" && row.kind != "comment") || !row.enabled) {
            item(row.enabled ? "Turn Off" : "Turn On", [this, triggerName, path = row.path, isEnabled = row.enabled] {
                this->editorModel.send(CommandText("triggers.line.enable")
                                           .argument(triggerName)
                                           .argument(path)
                                           .raw(isEnabled ? "0" : "1")
                                           .text());
            });
        }
        item("Delete", [this, triggerName, path = row.path] {
            this->editorModel.send(CommandText("triggers.line.delete").argument(triggerName).argument(path).text());
        });
        menu->set_child(*items);
        menu->set_parent(*top);
        auto click = Gtk::GestureClick::create();
        click->set_button(0);
        click->signal_pressed().connect([this, click = click.get(), menu, frame, path = row.path](int, double, double) {
            if (click->get_current_button() == GDK_BUTTON_SECONDARY) {
                menu->popup();
                return;
            }
            this->focusedLine = path;
            for (auto* sibling = frame->get_parent()->get_first_child(); sibling;
                 sibling = sibling->get_next_sibling()) {
                sibling->remove_css_class("focused-line");
            }
            frame->add_css_class("focused-line");
        });
        frame->add_controller(click);
        return *frame;
    }

    void TriggersPanel::fillText(const MapTriggerRow& trigger) {
        // A map opened (again) starts from the trigger's text, without the last Apply's answer.
        if (this->draftMap != this->editorModel.mapScene.key) {
            this->draftMap = this->editorModel.mapScene.key;
            this->draftOf.clear();
            this->appliedSerial = -1;
        }
        if (this->draftOf != trigger.name + "\n" + trigger.text) {
            this->draft = trigger.text;
            this->draftOf = trigger.name + "\n" + trigger.text;
        }
        auto* scroll = Gtk::make_managed<Gtk::ScrolledWindow>();
        auto* text = Gtk::make_managed<Gtk::TextView>();
        text->set_monospace(true);
        text->set_name("trigger.text");
        text->get_buffer()->set_text(this->draft);
        // The dark colors on a dark theme, picked by the theme's own text color (light text: a dark background), as the
        // Windows client picks them by the editor's background.
        const auto foreground = this->get_color();
        const bool dark =
            0.2126 * foreground.get_red() + 0.7152 * foreground.get_green() + 0.0722 * foreground.get_blue() > 0.5;
        this->highlighter.emplace(text->get_buffer(), dark);
        this->highlighter->highlight();
        text->get_buffer()->signal_changed().connect([this, text] {
            this->draft = text->get_buffer()->get_text();
            if (this->highlighter) {
                this->highlighter->highlight();
            }
        });
        text->set_top_margin(6);
        text->set_left_margin(6);
        this->textView = text;
        scroll->set_child(*text);
        scroll->set_min_content_height(280);
        scroll->set_vexpand(true);
        this->detail.append(*scroll);
        std::vector<std::tuple<int, int, std::string>> errors;
        const auto& triggers = this->editorModel.mapTriggers;
        const auto& apply = triggers.apply;
        if (apply.serial == this->appliedSerial && !apply.ok && apply.triggerName == trigger.name) {
            errors.emplace_back(apply.line, apply.column, apply.message);
        }
        if (this->draft == trigger.text) {
            for (const auto& error: triggers.errors) {
                if (error.triggerId == trigger.id) {
                    errors.emplace_back(error.line, error.column, error.message);
                }
            }
            for (const auto& error: triggers.runErrors) {
                if (error.triggerId == trigger.id) {
                    errors.emplace_back(error.line, error.column, "test play: " + error.message);
                }
            }
        }
        auto* buttons = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        auto* applyButton = Gtk::make_managed<Gtk::Button>("Apply");
        applyButton->set_name("trigger.apply");
        applyButton->add_css_class("suggested-action");
        applyButton->signal_clicked().connect([this, triggerName = trigger.name] {
            this->appliedSerial = this->editorModel.mapTriggers.apply.serial + 1;
            this->editorModel.send(CommandText("triggers.set_text").argument(triggerName).argument(this->draft).text());
        });
        auto* revert = Gtk::make_managed<Gtk::Button>("Revert");
        revert->set_name("trigger.revert");
        revert->signal_clicked().connect([this, original = trigger.text] {
            this->draft = original;
            Glib::signal_idle().connect_once([this] {
                this->fillDetail();
            });
        });
        buttons->append(*applyButton);
        buttons->append(*revert);
        auto& count = label("errors: " + std::to_string(errors.size()), {errors.empty() ? "dim-label" : "error"});
        count.set_name("trigger.textErrors");
        count.set_margin_start(12);
        buttons->append(count);
        this->detail.append(*buttons);
        std::vector<std::string> draftLines;
        std::size_t start = 0;
        while (start <= this->draft.size()) {
            const auto end = this->draft.find('\n', start);
            draftLines.push_back(this->draft.substr(start, end == std::string::npos ? std::string::npos : end - start));
            if (end == std::string::npos) {
                break;
            }
            start = end + 1;
        }
        for (const auto& [lineNumber, column, message]: errors) {
            auto* block = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 0);
            auto& heading =
                label("line " + std::to_string(lineNumber) + ", column " + std::to_string(column) + ": " + message,
                      {"error"});
            heading.set_name("trigger.textError");
            heading.set_wrap(true);
            block->append(heading);
            std::string shown;
            if (lineNumber >= 1 && std::size_t(lineNumber) <= draftLines.size()) {
                shown = draftLines.at(std::size_t(lineNumber - 1));
            }
            block->append(label(shown, {"monospace"}));
            block->append(label(std::string(std::size_t(std::max(0, column - 1)), ' ') + "^", {"monospace", "error"}));
            this->detail.append(*block);
        }
    }
}
