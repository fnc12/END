import AppKit

/// The icons in front of the trigger editor's section headers (Events, Conditions, Actions), as the
/// Warcraft III trigger editor had them. The one place to change them.
enum TriggerSectionIcon {
    static func of(_ section: String) -> String {
        switch section {
        case "events": return "🚩"
        case "conditions": return "❓"
        case "actions": return "⚡"
        default: return ""
        }
    }
}

/// The colors of the trigger text form in the text view. The tokens are the core's
/// (end_editor_trigger_tokens: the parser's own lexer, names told apart by the function table), so
/// every client colors the same pieces; this is only the palette, Xcode's default light and dark
/// themes, and where it goes. A line's colors depend only on that line, so an edit colors again just
/// the lines it touched (CodeTextView), at once while typing.
enum TriggerSyntax {
    static let font = NSFont.monospacedSystemFont(ofSize: NSFont.systemFontSize, weight: .regular)
    static let boldFont = NSFont.monospacedSystemFont(ofSize: NSFont.systemFontSize, weight: .bold)

    /// A color for the light and the dark appearance (Xcode's "Default (Light)" and "Default (Dark)").
    private static func color(light: UInt32, dark: UInt32) -> NSColor {
        NSColor(name: nil) { appearance in
            let hex = appearance.bestMatch(from: [.aqua, .darkAqua]) == .darkAqua ? dark : light
            return NSColor(srgbRed: CGFloat((hex >> 16) & 0xFF) / 255, green: CGFloat((hex >> 8) & 0xFF) / 255,
                           blue: CGFloat(hex & 0xFF) / 255, alpha: 1)
        }
    }

    static let keyword = color(light: 0x9B2393, dark: 0xFC5FA3)  // Keywords
    static let typeName = color(light: 0x3900A0, dark: 0xD0A8FF)  // Other Type Names
    static let event = color(light: 0x0B4F79, dark: 0x5DD8FF)  // Type Declarations
    static let call = color(light: 0x6C36A9, dark: 0xA167E6)  // Other Function and Method Names: conditions, functions
    static let action = color(light: 0x326D74, dark: 0x67B7A4)  // Project Function and Method Names
    static let predefinedVariable = color(light: 0x643820, dark: 0xFD8F3F)  // Preprocessor Statements
    static let variable = color(light: 0x0F68A0, dark: 0x41A1C0)  // Other Declarations
    static let text = color(light: 0xC41A16, dark: 0xFC6A5D)  // Strings
    static let number = color(light: 0x1C00CF, dark: 0xD0BF69)  // Numbers
    static let comment = color(light: 0x5D6C79, dark: 0x7F8C98)  // Comments
    static let error = NSColor.systemRed

    /// The core's tokens of the text, their places in UTF-16 units (NSString's).
    static func tokens(of text: String) -> [EndEditorTriggerToken] {
        let bytes = Array(text.utf8)
        return bytes.withUnsafeBufferPointer { buffer in
            buffer.withMemoryRebound(to: CChar.self) { characters -> [EndEditorTriggerToken] in
                guard let base = characters.baseAddress else { return [] }
                let length = Int32(characters.count)
                var tokens = [EndEditorTriggerToken](repeating: EndEditorTriggerToken(), count: 512)
                var count = Int(end_editor_trigger_tokens(base, length, &tokens, Int32(tokens.count)))
                if count > tokens.count {
                    tokens = [EndEditorTriggerToken](repeating: EndEditorTriggerToken(), count: count)
                    count = Int(end_editor_trigger_tokens(base, length, &tokens, Int32(tokens.count)))
                }
                return Array(tokens.prefix(count))
            }
        }
    }

    /// The attributes of a token kind on top of the plain text's.
    static func attributes(_ kind: UInt32) -> [NSAttributedString.Key: Any] {
        switch kind {
        case END_EDITOR_TOKEN_KEYWORD.rawValue: return [.foregroundColor: keyword, .font: boldFont]
        case END_EDITOR_TOKEN_TYPE.rawValue: return [.foregroundColor: typeName]
        case END_EDITOR_TOKEN_EVENT.rawValue: return [.foregroundColor: event]
        case END_EDITOR_TOKEN_CONDITION.rawValue, END_EDITOR_TOKEN_FUNCTION.rawValue: return [.foregroundColor: call]
        case END_EDITOR_TOKEN_ACTION.rawValue: return [.foregroundColor: action]
        case END_EDITOR_TOKEN_PREDEFINED_VARIABLE.rawValue: return [.foregroundColor: predefinedVariable]
        case END_EDITOR_TOKEN_VARIABLE.rawValue: return [.foregroundColor: variable]
        case END_EDITOR_TOKEN_TEXT.rawValue: return [.foregroundColor: text]
        case END_EDITOR_TOKEN_NUMBER.rawValue: return [.foregroundColor: number]
        case END_EDITOR_TOKEN_COMMENT.rawValue: return [.foregroundColor: comment]
        case END_EDITOR_TOKEN_ERROR.rawValue:
            return [.foregroundColor: error, .underlineStyle: NSUnderlineStyle.single.rawValue | NSUnderlineStyle.patternDot.rawValue,
                    .underlineColor: error]
        default: return [:]  // operators, punctuation: the plain text's color
        }
    }

    /// Colors the whole lines around range (an edit's): plain first, then each token.
    static func color(_ storage: NSTextStorage, in range: NSRange) {
        let string = storage.string as NSString
        guard range.location <= string.length else { return }
        let lines = string.lineRange(for: NSRange(location: range.location, length: min(range.length, string.length - range.location)))
        guard lines.length > 0 else { return }
        storage.removeAttribute(.underlineStyle, range: lines)
        storage.removeAttribute(.underlineColor, range: lines)
        storage.addAttributes([.foregroundColor: NSColor.textColor, .font: font], range: lines)
        for token in tokens(of: string.substring(with: lines)) {
            let tokenRange = NSRange(location: lines.location + Int(token.utf16_start), length: Int(token.utf16_length))
            guard NSMaxRange(tokenRange) <= NSMaxRange(lines) else { break }
            storage.addAttributes(attributes(token.kind), range: tokenRange)
        }
    }
}
