// The canonical printer of the text form: two spaces per level, one line per item, spaces around
// binary operators, the fewest parentheses the precedence needs, groups in a fixed order
// (categories, variables, initial values, triggers) separated by one blank line.

#include "end_triggers/text_form.h"

#include <string_view>

namespace etg {

    namespace {
        // Precedence levels, low to high; the parser's order.
        enum class Level : std::uint8_t {
            orLevel = 1,
            andLevel,
            notLevel,
            comparison,
            additive,
            multiplicative,
            negation,
            primary
        };

        Level levelOf(BinaryOp op) {
            switch (op) {
                case BinaryOp::or_:
                    return Level::orLevel;
                case BinaryOp::and_:
                    return Level::andLevel;
                case BinaryOp::eq:
                case BinaryOp::ne:
                case BinaryOp::lt:
                case BinaryOp::le:
                case BinaryOp::gt:
                case BinaryOp::ge:
                    return Level::comparison;
                case BinaryOp::add:
                case BinaryOp::sub:
                case BinaryOp::wrappingAdd:
                case BinaryOp::wrappingSub:
                    return Level::additive;
                default:
                    return Level::multiplicative;
            }
        }

        Level levelOf(const Expression& expression) {
            if (const auto* node = std::get_if<Binary>(&expression.node)) {
                return levelOf(node->op);
            }
            if (const auto* node = std::get_if<Unary>(&expression.node)) {
                return node->op == UnaryOp::not_ ? Level::notLevel : Level::negation;
            }
            return Level::primary;
        }

        class Printer {
          public:
            Printer(std::string& out, const FunctionTable& table) : out(out), table(table) {}

            void map(const TriggerMap& map) {
                this->out += "etg ";
                this->out += std::to_string(map.formatVersion);
                this->out += '\n';
                if (!map.categories.empty()) {
                    this->out += '\n';
                    for (const Category& category: map.categories) {
                        this->out += "category ";
                        this->quoted(category.name);
                        this->out += '\n';
                    }
                }
                if (!map.variables.empty()) {
                    this->out += '\n';
                    for (const Variable& variable: map.variables) {
                        this->out += "variable ";
                        this->out += typeName(variable.type);
                        this->out += ' ';
                        this->out += variable.name;
                        this->out += " = ";
                        this->expression(variable.initial);
                        this->out += '\n';
                    }
                }
                if (!map.predefinedInitials.empty()) {
                    this->out += '\n';
                    for (const PredefinedInitial& initial: map.predefinedInitials) {
                        this->out += "initial ";
                        this->variableRef(initial.variable);
                        this->out += " = ";
                        this->expression(initial.value);
                        this->out += '\n';
                    }
                }
                for (const Trigger& trigger: map.triggers) {
                    this->out += '\n';
                    this->trigger(trigger);
                }
            }

            void trigger(const Trigger& trigger) {
                this->out += "trigger ";
                this->quoted(trigger.name);
                if (!trigger.category.empty()) {
                    this->out += " category ";
                    this->quoted(trigger.category);
                }
                if (!trigger.enabled) {
                    this->out += " disabled";
                }
                if (!trigger.initiallyOn) {
                    this->out += " initially_off";
                }
                this->out += " {\n";
                if (!trigger.comment.empty()) {
                    std::string_view rest = trigger.comment;
                    for (;;) {
                        const std::size_t end = rest.find('\n');
                        this->indent(1);
                        this->comment(rest.substr(0, end));
                        this->out += '\n';
                        if (end == std::string_view::npos) {
                            break;
                        }
                        rest.remove_prefix(end + 1);
                    }
                }
                this->indent(1);
                this->out += "events {\n";
                for (const Event& event: trigger.events) {
                    this->lineStart(2, event.enabled);
                    this->call(event.call);
                    this->out += '\n';
                }
                this->indent(1);
                this->out += "}\n";
                if (!trigger.conditions.empty()) {
                    this->indent(1);
                    this->out += "conditions {\n";
                    for (const Condition& condition: trigger.conditions) {
                        this->lineStart(2, condition.enabled);
                        this->expression(condition.test);
                        this->out += '\n';
                    }
                    this->indent(1);
                    this->out += "}\n";
                }
                this->indent(1);
                this->out += "actions {\n";
                this->actions(trigger.actions, 2);
                this->indent(1);
                this->out += "}\n}\n";
            }

            void expression(const Expression& expression) {
                std::visit(
                    [this](const auto& node) {
                        this->node(node);
                    },
                    expression.node);
            }

          private:
            std::string& out;
            const FunctionTable& table;

            void indent(int level) {
                this->out.append(static_cast<std::size_t>(level) * 2, ' ');
            }
            void lineStart(int level, bool enabled) {
                this->indent(level);
                if (!enabled) {
                    this->out += "- ";
                }
            }
            void comment(std::string_view text) {
                this->out += '#';
                if (!text.empty()) {
                    this->out += ' ';
                    this->out += text;
                }
            }
            void quoted(std::string_view text) {
                this->out += '"';
                for (const char c: text) {
                    if (c == '"' || c == '\\') {
                        this->out += '\\';
                    }
                    this->out += c;
                }
                this->out += '"';
            }

            void actions(const std::vector<Action>& actions, int level) {
                for (const Action& action: actions) {
                    this->lineStart(level, action.enabled);
                    std::visit(
                        [this, level](const auto& node) {
                            this->action(node, level);
                        },
                        action.node);
                    this->out += '\n';
                }
            }
            void action(const ActionCall& node, int) {
                this->call(node.call);
            }
            void action(const SetVariable& node, int) {
                this->out += "set ";
                this->variableRef(node.variable);
                this->out += " = ";
                this->expression(node.value);
            }
            void action(const IfThenElse& node, int level) {
                this->out += "if ";
                this->expression(node.condition);
                this->out += " {\n";
                this->actions(node.then, level + 1);
                this->indent(level);
                this->out += '}';
                if (!node.otherwise.empty()) {
                    this->out += " else {\n";
                    this->actions(node.otherwise, level + 1);
                    this->indent(level);
                    this->out += '}';
                }
            }
            void action(const Comment& node, int) {
                this->comment(node.text);
            }

            void list(const std::vector<Expression>& items) {
                bool first = true;
                for (const Expression& item: items) {
                    if (!first) {
                        this->out += ", ";
                    }
                    first = false;
                    this->expression(item);
                }
            }
            void call(const Call& call) {
                this->out += this->table[call.function].id;
                this->out += '(';
                this->list(call.arguments);
                this->out += ')';
            }
            void variableRef(const VariableRef& variable) {
                this->out += variable.name;
                if (!variable.keys.empty()) {
                    this->out += '[';
                    this->list(variable.keys);
                    this->out += ']';
                }
            }
            void operand(const Expression& expression, bool parentheses) {
                if (parentheses) {
                    this->out += '(';
                }
                this->expression(expression);
                if (parentheses) {
                    this->out += ')';
                }
            }

            void node(const IntegerLiteral& node) {
                this->out += std::to_string(node.value);
            }
            void node(const BooleanLiteral& node) {
                this->out += node.value ? "true" : "false";
            }
            void node(const TextLiteral& node) {
                this->quoted(node.utf8);
            }
            void node(const VariableRef& node) {
                this->variableRef(node);
            }
            void node(const Call& node) {
                this->call(node);
            }
            void node(const Unary& node) {
                if (node.op == UnaryOp::not_) {
                    this->out += "not ";
                    this->operand(*node.operand, levelOf(*node.operand) < Level::notLevel);
                    return;
                }
                // -x; a literal or another negation in parentheses, since "-5" is the literal -5.
                const Level level = levelOf(*node.operand);
                const bool literal = std::holds_alternative<IntegerLiteral>(node.operand->node);
                this->out += '-';
                this->operand(*node.operand, level < Level::primary || literal);
            }
            void node(const Binary& node) {
                const Level level = levelOf(node.op);
                // Left associative, except comparisons, which do not chain.
                const bool chains = level != Level::comparison;
                this->operand(*node.left, chains ? levelOf(*node.left) < level : levelOf(*node.left) <= level);
                this->out += ' ';
                this->out += operatorText(node.op);
                this->out += ' ';
                this->operand(*node.right, levelOf(*node.right) <= level);
            }
        };
    }

    void print(const TriggerMap& map, std::string& out, const FunctionTable& table) {
        Printer(out, table).map(map);
    }
    void print(const Trigger& trigger, std::string& out, const FunctionTable& table) {
        Printer(out, table).trigger(trigger);
    }
    void print(const Expression& expression, std::string& out, const FunctionTable& table) {
        Printer(out, table).expression(expression);
    }
}
