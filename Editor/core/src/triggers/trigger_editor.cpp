#include "trigger_editor.h"

#include "argument_finder.h"
#include "line_parser.h"
#include "line_printer.h"
#include "reference_renamer.h"
#include "trigger_lines.h"

#include "end_triggers/keywords.h"
#include "end_triggers/printer.h"

#include <algorithm>

namespace end_editor {

    namespace {
        TriggerEditResult refused(std::string error) {
            return TriggerEditResult{std::move(error), {}};
        }

        TriggerEditResult done(std::string what) {
            return TriggerEditResult{{}, std::move(what)};
        }

        // A name of a category or a trigger: shown in the tree and written in quotes.
        std::string nameProblem(std::string_view name, std::string_view what) {
            if (name.empty()) {
                return std::string(what) + " needs a name";
            }
            if (name.size() > 200) {
                return std::string(what) + " names are at most 200 bytes";
            }
            if (std::any_of(name.begin(), name.end(), [](char character) {
                    return static_cast<unsigned char>(character) < 0x20;
                })) {
                return std::string(what) + " names are one line without tabs";
            }
            return "";
        }

        bool isIdentifier(std::string_view name) {
            if (name.empty() || name.size() > 100) {
                return false;
            }
            const auto letter = [](char character) {
                return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
                       character == '_';
            };
            if (!letter(name.front())) {
                return false;
            }
            return std::all_of(name.begin(), name.end(), [&](char character) {
                return letter(character) || (character >= '0' && character <= '9');
            });
        }

        template<class Node, class Entries>
        Node* findNamed(Entries& entries, std::string_view name) {
            for (auto& entry: entries) {
                if (auto* spanned = std::get_if<etg::Spanned<Node>>(&entry); spanned && spanned->node.name == name) {
                    return &spanned->node;
                }
            }
            return nullptr;
        }

        template<class Node, class Entries>
        std::optional<std::size_t> findNamedIndex(const Entries& entries, std::string_view name) {
            for (std::size_t index = 0; index < entries.size(); ++index) {
                const auto* spanned = std::get_if<etg::Spanned<Node>>(&entries.at(index));
                if (spanned && spanned->node.name == name) {
                    return index;
                }
            }
            return std::nullopt;
        }

        std::string quoted(std::string_view name) {
            return "\"" + std::string(name) + "\"";
        }

        // A path into the same list as `fromLinePath` at the same depth, or one of its if blocks:
        // the index at that depth, and whether `toLinePath` goes on below it.
        struct SharedList {
            std::size_t* index = nullptr;
            bool deeper = false;
        };

        // When `toLinePath` passes through the list `fromLinePath`'s line is in, its index there.
        std::optional<SharedList> sharedList(const LinePath& fromLinePath, LinePath& toLinePath) {
            if (fromLinePath.triggerSection != toLinePath.triggerSection) {
                return std::nullopt;
            }
            const auto depth = fromLinePath.blockSteps.size();
            if (toLinePath.blockSteps.size() < depth) {
                return std::nullopt;
            }
            if (depth == 0) {
                return SharedList{&toLinePath.index, !toLinePath.blockSteps.empty()};
            }
            if (fromLinePath.index != toLinePath.index) {
                return std::nullopt;
            }
            for (std::size_t step = 0; step + 1 < depth; ++step) {
                if (!(fromLinePath.blockSteps.at(step) == toLinePath.blockSteps.at(step))) {
                    return std::nullopt;
                }
            }
            if (fromLinePath.blockSteps.at(depth - 1).ifBranch != toLinePath.blockSteps.at(depth - 1).ifBranch) {
                return std::nullopt;
            }
            return SharedList{&toLinePath.blockSteps.at(depth - 1).index, toLinePath.blockSteps.size() > depth};
        }

        // Whether the line's kind fits the section (comments fit everywhere).
        std::string kindProblem(const TriggerLine& triggerLine, TriggerSection triggerSection) {
            if (std::holds_alternative<etg::Comment>(triggerLine.node)) {
                return "";
            }
            const bool fits =
                (triggerSection == TriggerSection::events && std::holds_alternative<etg::Event>(triggerLine.node)) ||
                (triggerSection == TriggerSection::conditions &&
                 std::holds_alternative<etg::Condition>(triggerLine.node)) ||
                (triggerSection == TriggerSection::actions && std::holds_alternative<etg::Action>(triggerLine.node));
            if (fits) {
                return "";
            }
            switch (triggerSection) {
                case TriggerSection::events:
                    return "Only events go into Events";
                case TriggerSection::conditions:
                    return "Only conditions go into Conditions";
                case TriggerSection::actions:
                    break;
            }
            return "Only actions go into Actions";
        }
    }

    TriggerEditor::TriggerEditor(etg::TriggerMap& triggerMap,
                                 const etg::FunctionTable& functionTable,
                                 const PredefinedDefaults& predefinedDefaults) :
        triggerMap(triggerMap), functionTable(functionTable), predefinedDefaults(predefinedDefaults) {}

    std::optional<std::size_t> TriggerEditor::triggerIndex(std::string_view name) const {
        return findNamedIndex<etg::Trigger>(this->triggerMap.triggers, name);
    }

    etg::Trigger* TriggerEditor::findTrigger(std::string_view name) {
        return findNamed<etg::Trigger>(this->triggerMap.triggers, name);
    }

    bool TriggerEditor::hasCategory(std::string_view name) const {
        return findNamedIndex<etg::Category>(this->triggerMap.categories, name).has_value();
    }

    std::size_t TriggerEditor::triggerCount(std::string_view categoryName) const {
        return std::size_t(
            std::count_if(this->triggerMap.triggers.begin(), this->triggerMap.triggers.end(), [&](const auto& entry) {
                const auto* trigger = std::get_if<etg::Spanned<etg::Trigger>>(&entry);
                return trigger && trigger->node.categoryName == categoryName;
            }));
    }

    std::size_t TriggerEditor::categoryEnd(std::string_view categoryName) const {
        auto end = this->triggerMap.triggers.size();
        for (std::size_t index = 0; index < this->triggerMap.triggers.size(); ++index) {
            const auto* trigger = std::get_if<etg::Spanned<etg::Trigger>>(&this->triggerMap.triggers.at(index));
            if (trigger && trigger->node.categoryName == categoryName) {
                end = index + 1;
            }
        }
        return end;
    }

    std::optional<std::size_t> TriggerEditor::initialIndex(const etg::VariableReference& variableReference) const {
        const etg::Printer printer(this->functionTable);
        const auto text = printer.print(variableReference);
        for (std::size_t index = 0; index < this->triggerMap.predefinedInitialValues.size(); ++index) {
            const auto* initial = std::get_if<etg::Spanned<etg::PredefinedInitialValue>>(
                &this->triggerMap.predefinedInitialValues.at(index));
            if (initial && printer.print(initial->node.variableReference.node) == text) {
                return index;
            }
        }
        return std::nullopt;
    }

    void TriggerEditor::renameTriggerReferences(std::string_view name, std::string_view newName) {
        const ReferenceRenamer referenceRenamer;
        referenceRenamer.renameTrigger(this->triggerMap, this->functionTable.findFunction("trigger"), name, newName);
    }

    void TriggerEditor::renameVariableReferences(std::string_view name, std::string_view newName) {
        const ReferenceRenamer referenceRenamer;
        referenceRenamer.renameVariable(this->triggerMap, name, newName);
    }

    TriggerEditResult TriggerEditor::edit(AddTriggerCategory&& addTriggerCategory) {
        if (auto problem = nameProblem(addTriggerCategory.name, "Categories"); !problem.empty()) {
            return refused(problem);
        }
        if (this->hasCategory(addTriggerCategory.name)) {
            return refused("There is a category " + quoted(addTriggerCategory.name) + " already");
        }
        this->triggerMap.categories.emplace_back(
            etg::Spanned<etg::Category>{{}, etg::Category{addTriggerCategory.name}});
        return done("Added the category " + quoted(addTriggerCategory.name));
    }

    TriggerEditResult TriggerEditor::edit(RenameTriggerCategory&& renameTriggerCategory) {
        auto* category = findNamed<etg::Category>(this->triggerMap.categories, renameTriggerCategory.name);
        if (!category) {
            return refused("No category " + quoted(renameTriggerCategory.name));
        }
        if (auto problem = nameProblem(renameTriggerCategory.newName, "Categories"); !problem.empty()) {
            return refused(problem);
        }
        if (renameTriggerCategory.newName != renameTriggerCategory.name &&
            this->hasCategory(renameTriggerCategory.newName)) {
            return refused("There is a category " + quoted(renameTriggerCategory.newName) + " already");
        }
        category->name = renameTriggerCategory.newName;
        for (auto& entry: this->triggerMap.triggers) {
            if (auto* trigger = std::get_if<etg::Spanned<etg::Trigger>>(&entry);
                trigger && trigger->node.categoryName == renameTriggerCategory.name) {
                trigger->node.categoryName = renameTriggerCategory.newName;
            }
        }
        return done("Renamed the category " + quoted(renameTriggerCategory.name) + " to " +
                    quoted(renameTriggerCategory.newName));
    }

    TriggerEditResult TriggerEditor::edit(DeleteTriggerCategory&& deleteTriggerCategory) {
        const auto index = findNamedIndex<etg::Category>(this->triggerMap.categories, deleteTriggerCategory.name);
        if (!index) {
            return refused("No category " + quoted(deleteTriggerCategory.name));
        }
        if (const auto count = this->triggerCount(deleteTriggerCategory.name); count > 0) {
            return refused("The category " + quoted(deleteTriggerCategory.name) +
                           " has triggers: " + std::to_string(count) + "; move or delete them first");
        }
        this->triggerMap.categories.erase(this->triggerMap.categories.begin() + std::ptrdiff_t(*index));
        return done("Deleted the category " + quoted(deleteTriggerCategory.name));
    }

    TriggerEditResult TriggerEditor::edit(AddTrigger&& addTrigger) {
        if (auto problem = nameProblem(addTrigger.name, "Triggers"); !problem.empty()) {
            return refused(problem);
        }
        if (!addTrigger.categoryName.empty() && !this->hasCategory(addTrigger.categoryName)) {
            return refused("No category " + quoted(addTrigger.categoryName));
        }
        if (this->triggerIndex(addTrigger.name)) {
            return refused("There is a trigger " + quoted(addTrigger.name) + " already");
        }
        etg::Trigger trigger;
        trigger.name = addTrigger.name;
        trigger.categoryName = addTrigger.categoryName;
        // Last in the run order: triggers added one by one run in the order they were added.
        this->triggerMap.triggers.emplace_back(etg::Spanned<etg::Trigger>{{}, std::move(trigger)});
        return done("Added the trigger " + quoted(addTrigger.name));
    }

    TriggerEditResult TriggerEditor::edit(RenameTrigger&& renameTrigger) {
        auto* trigger = this->findTrigger(renameTrigger.name);
        if (!trigger) {
            return refused("No trigger " + quoted(renameTrigger.name));
        }
        if (auto problem = nameProblem(renameTrigger.newName, "Triggers"); !problem.empty()) {
            return refused(problem);
        }
        if (renameTrigger.newName != renameTrigger.name && this->triggerIndex(renameTrigger.newName)) {
            return refused("There is a trigger " + quoted(renameTrigger.newName) + " already");
        }
        trigger->name = renameTrigger.newName;
        this->renameTriggerReferences(renameTrigger.name, renameTrigger.newName);
        return done("Renamed the trigger " + quoted(renameTrigger.name) + " to " + quoted(renameTrigger.newName));
    }

    TriggerEditResult TriggerEditor::edit(DeleteTrigger&& deleteTrigger) {
        const auto index = this->triggerIndex(deleteTrigger.name);
        if (!index) {
            return refused("No trigger " + quoted(deleteTrigger.name));
        }
        this->triggerMap.triggers.erase(this->triggerMap.triggers.begin() + std::ptrdiff_t(*index));
        return done("Deleted the trigger " + quoted(deleteTrigger.name));
    }

    TriggerEditResult TriggerEditor::edit(MoveTrigger&& moveTrigger) {
        const auto index = this->triggerIndex(moveTrigger.name);
        if (!index) {
            return refused("No trigger " + quoted(moveTrigger.name));
        }
        if (!moveTrigger.categoryName.empty() && !this->hasCategory(moveTrigger.categoryName)) {
            return refused("No category " + quoted(moveTrigger.categoryName));
        }
        auto& triggers = this->triggerMap.triggers;
        auto entry = std::move(triggers.at(*index));
        triggers.erase(triggers.begin() + std::ptrdiff_t(*index));
        std::get<etg::Spanned<etg::Trigger>>(entry).node.categoryName = moveTrigger.categoryName;
        // Before the index-th trigger of the category, else after its last one.
        auto at = this->categoryEnd(moveTrigger.categoryName);
        std::size_t seen = 0;
        for (std::size_t position = 0; position < triggers.size(); ++position) {
            const auto* trigger = std::get_if<etg::Spanned<etg::Trigger>>(&triggers.at(position));
            if (trigger && trigger->node.categoryName == moveTrigger.categoryName) {
                if (seen == moveTrigger.index) {
                    at = position;
                    break;
                }
                ++seen;
            }
        }
        triggers.insert(triggers.begin() + std::ptrdiff_t(at), std::move(entry));
        const auto where =
            moveTrigger.categoryName.empty() ? std::string("no category") : quoted(moveTrigger.categoryName);
        return done("Moved the trigger " + quoted(moveTrigger.name) + " to " + where);
    }

    TriggerEditResult TriggerEditor::edit(SetTriggerFlags&& setTriggerFlags) {
        auto* trigger = this->findTrigger(setTriggerFlags.name);
        if (!trigger) {
            return refused("No trigger " + quoted(setTriggerFlags.name));
        }
        trigger->enabled = setTriggerFlags.enabled;
        trigger->initiallyOn = setTriggerFlags.initiallyOn;
        return done(quoted(setTriggerFlags.name) + ": enabled " + (setTriggerFlags.enabled ? "yes" : "no") +
                    ", initially on " + (setTriggerFlags.initiallyOn ? "yes" : "no"));
    }

    TriggerEditResult TriggerEditor::edit(SetTriggerComment&& setTriggerComment) {
        auto* trigger = this->findTrigger(setTriggerComment.name);
        if (!trigger) {
            return refused("No trigger " + quoted(setTriggerComment.name));
        }
        trigger->comments.clear();
        for (auto& line: setTriggerComment.lines) {
            trigger->comments.push_back(etg::Spanned<etg::Comment>{{}, etg::Comment{std::move(line)}});
        }
        return done(quoted(setTriggerComment.name) + ": comment changed");
    }

    TriggerEditResult TriggerEditor::edit(SetTriggerText&& setTriggerText) {
        const auto index = this->triggerIndex(setTriggerText.name);
        if (!index) {
            return refused("No trigger " + quoted(setTriggerText.name));
        }
        auto& trigger = setTriggerText.trigger;
        if (auto problem = nameProblem(trigger.name, "Triggers"); !problem.empty()) {
            return refused(problem);
        }
        if (trigger.name != setTriggerText.name && this->triggerIndex(trigger.name)) {
            return refused("There is a trigger " + quoted(trigger.name) + " already");
        }
        if (!trigger.categoryName.empty() && !this->hasCategory(trigger.categoryName)) {
            return refused("No category " + quoted(trigger.categoryName) + "; add it first");
        }
        const auto name = trigger.name;
        this->triggerMap.triggers.at(*index) = etg::Spanned<etg::Trigger>{{}, std::move(trigger)};
        if (name != setTriggerText.name) {
            this->renameTriggerReferences(setTriggerText.name, name);
        }
        return done(quoted(name) + ": text applied");
    }

    TriggerEditResult TriggerEditor::edit(SetTriggerRunOrder&& setTriggerRunOrder) {
        const auto index = this->triggerIndex(setTriggerRunOrder.name);
        if (!index) {
            return refused("No trigger " + quoted(setTriggerRunOrder.name));
        }
        auto& triggers = this->triggerMap.triggers;
        // The position among the triggers (the set's top-level comments are not counted).
        std::size_t current = 0;
        for (std::size_t position = 0; position < *index; ++position) {
            current += std::holds_alternative<etg::Spanned<etg::Trigger>>(triggers.at(position)) ? 1 : 0;
        }
        auto entry = std::move(triggers.at(*index));
        triggers.erase(triggers.begin() + std::ptrdiff_t(*index));
        auto at = triggers.size();
        std::size_t seen = 0;
        for (std::size_t position = 0; position < triggers.size(); ++position) {
            if (std::holds_alternative<etg::Spanned<etg::Trigger>>(triggers.at(position))) {
                if (seen == setTriggerRunOrder.position) {
                    at = position;
                    break;
                }
                ++seen;
            }
        }
        triggers.insert(triggers.begin() + std::ptrdiff_t(at), std::move(entry));
        const auto count = std::size_t(std::count_if(triggers.begin(), triggers.end(), [](const auto& item) {
            return std::holds_alternative<etg::Spanned<etg::Trigger>>(item);
        }));
        const auto runs = std::min(setTriggerRunOrder.position, count - 1);
        if (runs == current) {
            return refused(quoted(setTriggerRunOrder.name) + " runs " + std::to_string(runs + 1) + " of " +
                           std::to_string(count) + " already");
        }
        return done(quoted(setTriggerRunOrder.name) + " runs " + std::to_string(runs + 1) + " of " +
                    std::to_string(count));
    }

    TriggerEditResult TriggerEditor::edit(SetTriggerSetText&& setTriggerSetText) {
        auto& triggerMap = setTriggerSetText.triggerMap;
        const auto hasComment = [](const auto& entries) {
            return std::any_of(entries.begin(), entries.end(), [](const auto& entry) {
                return std::holds_alternative<etg::Spanned<etg::Comment>>(entry);
            });
        };
        if (hasComment(triggerMap.categories) || hasComment(triggerMap.variables) ||
            hasComment(triggerMap.predefinedInitialValues) || hasComment(triggerMap.triggers)) {
            return refused("The map file has no place for a comment outside a trigger: put it inside one (its first "
                           "lines are the trigger's comment)");
        }
        std::vector<std::string> categoryNames;
        for (const auto& entry: triggerMap.categories) {
            const auto& name = std::get<etg::Spanned<etg::Category>>(entry).node.name;
            if (auto problem = nameProblem(name, "Categories"); !problem.empty()) {
                return refused(problem);
            }
            if (std::find(categoryNames.begin(), categoryNames.end(), name) != categoryNames.end()) {
                return refused("The category " + quoted(name) + " is there twice");
            }
            categoryNames.push_back(name);
        }
        std::vector<std::string> triggerNames;
        for (const auto& entry: triggerMap.triggers) {
            const auto& trigger = std::get<etg::Spanned<etg::Trigger>>(entry).node;
            if (auto problem = nameProblem(trigger.name, "Triggers"); !problem.empty()) {
                return refused(problem);
            }
            if (std::find(triggerNames.begin(), triggerNames.end(), trigger.name) != triggerNames.end()) {
                return refused("The trigger " + quoted(trigger.name) + " is there twice");
            }
            if (!trigger.categoryName.empty() &&
                std::find(categoryNames.begin(), categoryNames.end(), trigger.categoryName) == categoryNames.end()) {
                return refused("The trigger " + quoted(trigger.name) + " is in the category " +
                               quoted(trigger.categoryName) + ", which the text does not list");
            }
            triggerNames.push_back(trigger.name);
        }
        this->triggerMap = std::move(triggerMap);
        return done("The trigger set: " + std::to_string(triggerNames.size()) + " triggers in " +
                    std::to_string(categoryNames.size()) + " categories, in their written order");
    }

    TriggerEditResult TriggerEditor::edit(AddTriggerLine&& addTriggerLine) {
        auto* trigger = this->findTrigger(addTriggerLine.name);
        if (!trigger) {
            return refused("No trigger " + quoted(addTriggerLine.name));
        }
        if (auto problem = kindProblem(addTriggerLine.triggerLine, addTriggerLine.linePath.triggerSection);
            !problem.empty()) {
            return refused(problem);
        }
        const TriggerLines triggerLines;
        const LinePrinter linePrinter(this->functionTable);
        const auto text = linePrinter.print(addTriggerLine.triggerLine);
        if (auto problem = triggerLines.put(*trigger, addTriggerLine.linePath, std::move(addTriggerLine.triggerLine));
            !problem.empty()) {
            return refused(problem);
        }
        return done(quoted(addTriggerLine.name) + ": added " + text);
    }

    TriggerEditResult TriggerEditor::edit(SetTriggerLine&& setTriggerLine) {
        auto* trigger = this->findTrigger(setTriggerLine.name);
        if (!trigger) {
            return refused("No trigger " + quoted(setTriggerLine.name));
        }
        if (auto problem = kindProblem(setTriggerLine.triggerLine, setTriggerLine.linePath.triggerSection);
            !problem.empty()) {
            return refused(problem);
        }
        const TriggerLines triggerLines;
        auto taken = triggerLines.take(*trigger, setTriggerLine.linePath);
        if (auto* error = std::get_if<std::string>(&taken)) {
            return refused(*error);
        }
        auto& old = std::get<TriggerLine>(taken);
        auto& line = setTriggerLine.triggerLine;
        // An if given a new condition keeps its blocks.
        if (auto* oldAction = std::get_if<etg::Action>(&old.node)) {
            auto* oldIf = std::get_if<etg::IfThenElse>(&oldAction->node);
            auto* newAction = std::get_if<etg::Action>(&line.node);
            auto* newIf = newAction ? std::get_if<etg::IfThenElse>(&newAction->node) : nullptr;
            if (oldIf && newIf) {
                newIf->thenActions = std::move(oldIf->thenActions);
                newIf->elseActions = std::move(oldIf->elseActions);
            } else if (oldIf && (!oldIf->thenActions.empty() || !oldIf->elseActions.empty())) {
                return refused("This if has lines in its blocks; delete them first or keep it an if");
            }
        }
        const LinePrinter linePrinter(this->functionTable);
        const auto text = linePrinter.print(line);
        if (auto problem = triggerLines.put(*trigger, setTriggerLine.linePath, std::move(line)); !problem.empty()) {
            return refused(problem);
        }
        return done(quoted(setTriggerLine.name) + ": " + text);
    }

    TriggerEditResult TriggerEditor::edit(MoveTriggerLine&& moveTriggerLine) {
        auto* trigger = this->findTrigger(moveTriggerLine.name);
        if (!trigger) {
            return refused("No trigger " + quoted(moveTriggerLine.name));
        }
        const TriggerLines triggerLines;
        auto toLinePath = moveTriggerLine.toLinePath;
        if (auto problem = triggerLines.checkInsertion(*trigger, toLinePath); !problem.empty()) {
            return refused(problem);
        }
        // `to` is a place in the trigger before the move: after the line is taken out, an index past
        // it in the same list is one less, and a place inside the line itself does not exist.
        const auto fromIndex = moveTriggerLine.fromLinePath.lineIndex();
        if (auto shared = sharedList(moveTriggerLine.fromLinePath, toLinePath)) {
            if (*shared->index == fromIndex && shared->deeper) {
                return refused("A line cannot go into itself");
            }
            if (*shared->index > fromIndex) {
                --*shared->index;
            }
        }
        auto taken = triggerLines.take(*trigger, moveTriggerLine.fromLinePath);
        if (auto* error = std::get_if<std::string>(&taken)) {
            return refused(*error);
        }
        auto& line = std::get<TriggerLine>(taken);
        if (auto problem = kindProblem(line, toLinePath.triggerSection); !problem.empty()) {
            return refused(problem);
        }
        const LinePrinter linePrinter(this->functionTable);
        const auto text = linePrinter.print(line);
        if (auto problem = triggerLines.put(*trigger, toLinePath, std::move(line)); !problem.empty()) {
            return refused(problem);
        }
        return done(quoted(moveTriggerLine.name) + ": moved " + text);
    }

    TriggerEditResult TriggerEditor::edit(DeleteTriggerLine&& deleteTriggerLine) {
        auto* trigger = this->findTrigger(deleteTriggerLine.name);
        if (!trigger) {
            return refused("No trigger " + quoted(deleteTriggerLine.name));
        }
        const TriggerLines triggerLines;
        auto taken = triggerLines.take(*trigger, deleteTriggerLine.linePath);
        if (auto* error = std::get_if<std::string>(&taken)) {
            return refused(*error);
        }
        const LinePrinter linePrinter(this->functionTable);
        return done(quoted(deleteTriggerLine.name) + ": deleted " + linePrinter.print(std::get<TriggerLine>(taken)));
    }

    TriggerEditResult TriggerEditor::edit(EnableTriggerLine&& enableTriggerLine) {
        auto* trigger = this->findTrigger(enableTriggerLine.name);
        if (!trigger) {
            return refused("No trigger " + quoted(enableTriggerLine.name));
        }
        const TriggerLines triggerLines;
        auto taken = triggerLines.take(*trigger, enableTriggerLine.linePath);
        if (auto* error = std::get_if<std::string>(&taken)) {
            return refused(*error);
        }
        auto& line = std::get<TriggerLine>(taken);
        const LinePrinter linePrinter(this->functionTable);
        const auto name = quoted(enableTriggerLine.name);
        if (!enableTriggerLine.enabled) {
            if (const auto* action = std::get_if<etg::Action>(&line.node);
                action && std::holds_alternative<etg::IfThenElse>(action->node)) {
                return refused("An if block cannot be turned off as one line; turn off its lines");
            }
            if (std::holds_alternative<etg::Comment>(line.node)) {
                return refused("This line is off already");
            }
            auto text = linePrinter.print(line);
            TriggerLine comment{etg::Comment{text}};
            if (auto problem = triggerLines.put(*trigger, enableTriggerLine.linePath, std::move(comment));
                !problem.empty()) {
                return refused(problem);
            }
            return done(name + ": turned off " + text);
        }
        const auto* comment = std::get_if<etg::Comment>(&line.node);
        if (!comment) {
            return refused("This line is on already");
        }
        const LineParser lineParser(this->functionTable);
        auto parsed = lineParser.parse(enableTriggerLine.linePath.triggerSection, comment->text);
        if (auto* error = std::get_if<etg::Error>(&parsed)) {
            return refused("This comment is not a line: " + error->message);
        }
        auto& enabled = std::get<TriggerLine>(parsed);
        if (std::holds_alternative<etg::Comment>(enabled.node)) {
            return refused("This comment is not a line");
        }
        const auto text = comment->text;
        if (auto problem = triggerLines.put(*trigger, enableTriggerLine.linePath, std::move(enabled));
            !problem.empty()) {
            return refused(problem);
        }
        return done(name + ": turned on " + text);
    }

    TriggerEditResult TriggerEditor::edit(SetTriggerArgument&& setTriggerArgument) {
        auto* trigger = this->findTrigger(setTriggerArgument.name);
        if (!trigger) {
            return refused("No trigger " + quoted(setTriggerArgument.name));
        }
        const ArgumentFinder argumentFinder;
        auto found = argumentFinder.find(*trigger, setTriggerArgument.argumentPath);
        if (auto* error = std::get_if<std::string>(&found)) {
            return refused(*error);
        }
        const etg::Printer printer(this->functionTable);
        const auto text = printer.print(setTriggerArgument.expression.node);
        auto& slot = std::get<ArgumentFinder::Slot>(found);
        if (auto* variableReference = std::get_if<etg::VariableReference*>(&slot)) {
            auto* newReference = std::get_if<etg::VariableReference>(&setTriggerArgument.expression.node.node);
            if (!newReference) {
                return refused("A set line sets a variable: " + text + " is not one");
            }
            **variableReference = std::move(*newReference);
        } else {
            *std::get<etg::Expression*>(slot) = std::move(setTriggerArgument.expression.node);
        }
        return done(quoted(setTriggerArgument.name) + ": " + setTriggerArgument.argumentPath.describe() + " = " + text);
    }

    TriggerEditResult TriggerEditor::edit(AddTriggerVariable&& addTriggerVariable) {
        if (!isIdentifier(addTriggerVariable.name) || etg::isKeyword(addTriggerVariable.name)) {
            return refused("A variable name is a word of letters, digits and _ (not starting with a digit, not a "
                           "keyword): " +
                           quoted(addTriggerVariable.name));
        }
        if (findNamed<etg::Variable>(this->triggerMap.variables, addTriggerVariable.name) ||
            this->functionTable.findPredefinedVariable(addTriggerVariable.name)) {
            return refused("There is a variable " + addTriggerVariable.name + " already");
        }
        etg::Variable variable;
        variable.name = addTriggerVariable.name;
        variable.valueType = addTriggerVariable.valueType;
        variable.initialExpression = std::move(addTriggerVariable.initialExpression);
        this->triggerMap.variables.emplace_back(etg::Spanned<etg::Variable>{{}, std::move(variable)});
        return done("Added the variable " + addTriggerVariable.name);
    }

    TriggerEditResult TriggerEditor::edit(SetTriggerVariable&& setTriggerVariable) {
        auto* variable = findNamed<etg::Variable>(this->triggerMap.variables, setTriggerVariable.name);
        if (!variable) {
            return refused("No variable " + setTriggerVariable.name);
        }
        if (setTriggerVariable.newName != setTriggerVariable.name) {
            if (!isIdentifier(setTriggerVariable.newName) || etg::isKeyword(setTriggerVariable.newName)) {
                return refused("A variable name is a word of letters, digits and _ (not starting with a digit, not "
                               "a keyword): " +
                               quoted(setTriggerVariable.newName));
            }
            if (findNamed<etg::Variable>(this->triggerMap.variables, setTriggerVariable.newName) ||
                this->functionTable.findPredefinedVariable(setTriggerVariable.newName)) {
                return refused("There is a variable " + setTriggerVariable.newName + " already");
            }
        }
        variable->name = setTriggerVariable.newName;
        variable->valueType = setTriggerVariable.valueType;
        variable->initialExpression = std::move(setTriggerVariable.initialExpression);
        if (setTriggerVariable.newName != setTriggerVariable.name) {
            this->renameVariableReferences(setTriggerVariable.name, setTriggerVariable.newName);
        }
        return done("Changed the variable " + setTriggerVariable.newName);
    }

    TriggerEditResult TriggerEditor::edit(DeleteTriggerVariable&& deleteTriggerVariable) {
        const auto index = findNamedIndex<etg::Variable>(this->triggerMap.variables, deleteTriggerVariable.name);
        if (!index) {
            return refused("No variable " + deleteTriggerVariable.name);
        }
        this->triggerMap.variables.erase(this->triggerMap.variables.begin() + std::ptrdiff_t(*index));
        return done("Deleted the variable " + deleteTriggerVariable.name);
    }

    TriggerEditResult TriggerEditor::edit(SetPredefinedInitial&& setPredefinedInitial) {
        const auto& variableReference = setPredefinedInitial.variableReference.node;
        if (!this->functionTable.findPredefinedVariable(variableReference.name)) {
            return refused("Not a predefined variable: " + variableReference.name);
        }
        const etg::Printer printer(this->functionTable);
        const auto variableText = printer.print(variableReference);
        const auto valueText = printer.print(setPredefinedInitial.expression.node);
        const auto index = this->initialIndex(variableReference);
        const auto defaultValue = this->predefinedDefaults.defaultValue(variableReference);
        const auto* literal = std::get_if<etg::IntegerLiteral>(&setPredefinedInitial.expression.node.node);
        auto& initials = this->triggerMap.predefinedInitialValues;
        if (defaultValue && literal && literal->value == *defaultValue) {
            // The default: nothing is stored (and the variable is not purple).
            if (index) {
                initials.erase(initials.begin() + std::ptrdiff_t(*index));
            }
            return done(variableText + " back to its default " + valueText);
        }
        etg::PredefinedInitialValue predefinedInitialValue;
        predefinedInitialValue.variableReference = std::move(setPredefinedInitial.variableReference);
        predefinedInitialValue.expression = std::move(setPredefinedInitial.expression);
        if (index) {
            initials.at(*index) = etg::Spanned<etg::PredefinedInitialValue>{{}, std::move(predefinedInitialValue)};
        } else {
            initials.emplace_back(etg::Spanned<etg::PredefinedInitialValue>{{}, std::move(predefinedInitialValue)});
        }
        return done(variableText + " starts at " + valueText);
    }

    TriggerEditResult TriggerEditor::edit(ClearPredefinedInitial&& clearPredefinedInitial) {
        const etg::Printer printer(this->functionTable);
        const auto variableText = printer.print(clearPredefinedInitial.variableReference.node);
        const auto index = this->initialIndex(clearPredefinedInitial.variableReference.node);
        if (!index) {
            return refused(variableText + " has no initial value on this map");
        }
        auto& initials = this->triggerMap.predefinedInitialValues;
        initials.erase(initials.begin() + std::ptrdiff_t(*index));
        return done(variableText + " back to its default");
    }
}
