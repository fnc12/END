using System.Text;

namespace EndEditor.Core;

/// A command line for the core (editor_core_c.h): its name and arguments, tab separated, each
/// argument escaped the way the core reads it once (a line break \n, a tab \t, a backslash \;
/// "\r\n" is one line break). Every command with text from the user or a path goes through it: a
/// Windows path's backslashes too.
public static class CommandText
{
    public static string Of(string name, params string[] arguments) =>
        string.Join('\t', new[] { name }.Concat(arguments.Select(Escape)));

    /// One argument of a command, escaped.
    public static string Escape(string text)
    {
        var escaped = new StringBuilder(text.Length);
        for (var at = 0; at < text.Length; ++at)
        {
            switch (text[at])
            {
                case '\\': escaped.Append("\\\\"); break;
                case '\t': escaped.Append("\\t"); break;
                case '\n': escaped.Append("\\n"); break;
                case '\r':
                    escaped.Append("\\n");
                    if (at + 1 < text.Length && text[at + 1] == '\n') ++at;
                    break;
                default: escaped.Append(text[at]); break;
            }
        }
        return escaped.ToString();
    }
}
