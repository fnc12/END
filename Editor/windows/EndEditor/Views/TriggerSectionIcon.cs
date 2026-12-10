namespace EndEditor.Views;

/// The icons in front of the trigger editor's section headers (Events, Conditions, Actions), as the Warcraft III trigger
/// editor had them; drawn in color by ColorEmoji. The one place to change them (macOS: TriggerSectionIcon in
/// macos/TriggerSyntax.swift).
internal static class TriggerSectionIcon
{
    public static string Of(string section) => section switch
    {
        "events" => "🚩",
        "conditions" => "❓",
        "actions" => "⚡",
        _ => "",
    };
}
