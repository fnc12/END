#include "trigger_lines.h"

#include <vector>

namespace end_editor {

    namespace {
        using ActionList = std::vector<etg::Spanned<etg::Action>>;

        std::string noLine(const LinePath& linePath) {
            return "No line " + linePath.describe() + " in this trigger";
        }

        // The action list the path's line is in (the if blocks on the way walked), nullptr when the
        // path leads nowhere. `insertion`: the last index may be the list's size.
        ActionList* actionList(etg::Trigger& trigger, const LinePath& linePath, bool insertion) {
            ActionList* list = &trigger.actions;
            std::size_t position = linePath.index;
            for (const auto& blockStep: linePath.blockSteps) {
                if (position >= list->size()) {
                    return nullptr;
                }
                auto* ifThenElse = std::get_if<etg::IfThenElse>(&list->at(position).node.node);
                if (!ifThenElse) {
                    return nullptr;
                }
                list =
                    blockStep.ifBranch == IfBranch::thenActions ? &ifThenElse->thenActions : &ifThenElse->elseActions;
                position = blockStep.index;
            }
            const std::size_t limit = insertion ? list->size() + 1 : list->size();
            if (position >= limit) {
                return nullptr;
            }
            return list;
        }

        template<class Entries>
        bool fits(const Entries& entries, std::size_t index, bool insertion) {
            return index < entries.size() + (insertion ? 1 : 0);
        }

        std::string kindRefusal(TriggerSection triggerSection) {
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

    std::variant<TriggerLine, std::string> TriggerLines::take(etg::Trigger& trigger, const LinePath& linePath) const {
        const auto index = linePath.lineIndex();
        switch (linePath.triggerSection) {
            case TriggerSection::events: {
                if (!fits(trigger.events, index, false)) {
                    return noLine(linePath);
                }
                auto entry = std::move(trigger.events.at(index));
                trigger.events.erase(trigger.events.begin() + std::ptrdiff_t(index));
                if (auto* comment = std::get_if<etg::Spanned<etg::Comment>>(&entry)) {
                    return TriggerLine{std::move(comment->node)};
                }
                return TriggerLine{std::move(std::get<etg::Spanned<etg::Event>>(entry).node)};
            }
            case TriggerSection::conditions: {
                if (!fits(trigger.conditions, index, false)) {
                    return noLine(linePath);
                }
                auto entry = std::move(trigger.conditions.at(index));
                trigger.conditions.erase(trigger.conditions.begin() + std::ptrdiff_t(index));
                if (auto* comment = std::get_if<etg::Spanned<etg::Comment>>(&entry)) {
                    return TriggerLine{std::move(comment->node)};
                }
                return TriggerLine{std::move(std::get<etg::Spanned<etg::Condition>>(entry).node)};
            }
            case TriggerSection::actions:
                break;
        }
        auto* list = actionList(trigger, linePath, false);
        if (!list) {
            return noLine(linePath);
        }
        auto action = std::move(list->at(index).node);
        list->erase(list->begin() + std::ptrdiff_t(index));
        if (auto* comment = std::get_if<etg::Comment>(&action.node)) {
            return TriggerLine{std::move(*comment)};
        }
        return TriggerLine{std::move(action)};
    }

    std::string TriggerLines::checkInsertion(etg::Trigger& trigger, const LinePath& linePath) const {
        const auto index = linePath.lineIndex();
        switch (linePath.triggerSection) {
            case TriggerSection::events:
                return fits(trigger.events, index, true) ? std::string() : noLine(linePath);
            case TriggerSection::conditions:
                return fits(trigger.conditions, index, true) ? std::string() : noLine(linePath);
            case TriggerSection::actions:
                break;
        }
        return actionList(trigger, linePath, true) ? std::string() : noLine(linePath);
    }

    std::string TriggerLines::put(etg::Trigger& trigger, const LinePath& linePath, TriggerLine&& triggerLine) const {
        if (auto problem = this->checkInsertion(trigger, linePath); !problem.empty()) {
            return problem;
        }
        const auto index = std::ptrdiff_t(linePath.lineIndex());
        auto& node = triggerLine.node;
        switch (linePath.triggerSection) {
            case TriggerSection::events:
                if (auto* comment = std::get_if<etg::Comment>(&node)) {
                    trigger.events.insert(trigger.events.begin() + index,
                                          etg::Spanned<etg::Comment>{{}, std::move(*comment)});
                    return "";
                }
                if (auto* event = std::get_if<etg::Event>(&node)) {
                    trigger.events.insert(trigger.events.begin() + index,
                                          etg::Spanned<etg::Event>{{}, std::move(*event)});
                    return "";
                }
                return kindRefusal(linePath.triggerSection);
            case TriggerSection::conditions:
                if (auto* comment = std::get_if<etg::Comment>(&node)) {
                    trigger.conditions.insert(trigger.conditions.begin() + index,
                                              etg::Spanned<etg::Comment>{{}, std::move(*comment)});
                    return "";
                }
                if (auto* condition = std::get_if<etg::Condition>(&node)) {
                    trigger.conditions.insert(trigger.conditions.begin() + index,
                                              etg::Spanned<etg::Condition>{{}, std::move(*condition)});
                    return "";
                }
                return kindRefusal(linePath.triggerSection);
            case TriggerSection::actions:
                break;
        }
        auto* list = actionList(trigger, linePath, true);
        if (auto* comment = std::get_if<etg::Comment>(&node)) {
            etg::Action action;
            action.node = std::move(*comment);
            list->insert(list->begin() + index, etg::Spanned<etg::Action>{{}, std::move(action)});
            return "";
        }
        if (auto* action = std::get_if<etg::Action>(&node)) {
            list->insert(list->begin() + index, etg::Spanned<etg::Action>{{}, std::move(*action)});
            return "";
        }
        return kindRefusal(linePath.triggerSection);
    }

    std::variant<TriggerLines::LineNode, std::string> TriggerLines::find(etg::Trigger& trigger,
                                                                         const LinePath& linePath) const {
        const auto index = linePath.lineIndex();
        switch (linePath.triggerSection) {
            case TriggerSection::events: {
                if (!fits(trigger.events, index, false)) {
                    return noLine(linePath);
                }
                auto& entry = trigger.events.at(index);
                if (auto* comment = std::get_if<etg::Spanned<etg::Comment>>(&entry)) {
                    return LineNode{&comment->node};
                }
                return LineNode{&std::get<etg::Spanned<etg::Event>>(entry).node};
            }
            case TriggerSection::conditions: {
                if (!fits(trigger.conditions, index, false)) {
                    return noLine(linePath);
                }
                auto& entry = trigger.conditions.at(index);
                if (auto* comment = std::get_if<etg::Spanned<etg::Comment>>(&entry)) {
                    return LineNode{&comment->node};
                }
                return LineNode{&std::get<etg::Spanned<etg::Condition>>(entry).node};
            }
            case TriggerSection::actions:
                break;
        }
        auto* list = actionList(trigger, linePath, false);
        if (!list) {
            return noLine(linePath);
        }
        auto& action = list->at(index).node;
        if (auto* comment = std::get_if<etg::Comment>(&action.node)) {
            return LineNode{comment};
        }
        return LineNode{&action};
    }
}
