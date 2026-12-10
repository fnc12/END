using System.Windows;
using System.Windows.Media;
using EndEditor.Core;
using ICSharpCode.AvalonEdit;
using ICSharpCode.AvalonEdit.Document;
using ICSharpCode.AvalonEdit.Rendering;

namespace EndEditor.Views;

/// The trigger's text form in the Text view: a code editor (AvalonEdit: line numbers, undo, a plain text model) colored
/// by the core's tokens (Native.TriggerTokens: the parser's own lexer, names told apart by the function table), so the
/// clients color the same pieces. The palette is Visual Studio's light and dark themes, picked by the editor's
/// background (the theme's window color). A line's colors depend only on that line, so each line is tokenized when it is drawn and kept by its
/// text: typing tokenizes just the line typed in.
internal sealed class TriggerCodeEditor : TextEditor
{
    private readonly TokenColorizer colorizer;

    public TriggerCodeEditor(string text)
    {
        FontFamily = new FontFamily("Consolas");
        FontSize = 13;
        ShowLineNumbers = true;
        WordWrap = false;
        Options.EnableHyperlinks = false;
        Options.EnableEmailHyperlinks = false;
        Options.HighlightCurrentLine = false;
        HorizontalScrollBarVisibility = System.Windows.Controls.ScrollBarVisibility.Auto;
        VerticalScrollBarVisibility = System.Windows.Controls.ScrollBarVisibility.Auto;
        // The theme's brushes (Themes/Palette.cs): they change color in place with the Windows app mode, and the
        // editor follows (OnPropertyChanged hooks their Changed).
        Background = Ui.WindowBrush;
        Foreground = Ui.TextBrush;
        BorderBrush = Ui.BorderBrush;
        BorderThickness = new Thickness(1);
        Padding = new Thickness(4, 2, 2, 2);
        colorizer = new TokenColorizer(this);
        TextArea.TextView.LineTransformers.Add(colorizer);
        Text = text;
    }

    /// Whether the editor shows the dark palette: its background is dark.
    public bool Dark => Background is SolidColorBrush brush &&
                        0.2126 * brush.Color.R + 0.7152 * brush.Color.G + 0.0722 * brush.Color.B < 128;

    protected override void OnPropertyChanged(DependencyPropertyChangedEventArgs e)
    {
        base.OnPropertyChanged(e);
        if (e.Property == BackgroundProperty || e.Property == ForegroundProperty)
        {
            // A theme's brush changes its color in place: follow it.
            if (e.OldValue is Brush { IsFrozen: false } old) old.Changed -= Repaint;
            if (e.NewValue is Brush { IsFrozen: false } fresh) fresh.Changed += Repaint;
            Repaint(this, EventArgs.Empty);
        }
    }

    private void Repaint(object? sender, EventArgs e)
    {
        LineNumbersForeground = Dark ? TriggerCodePalette.Dark.LineNumber : TriggerCodePalette.Light.LineNumber;
        TextArea.Caret.CaretBrush = Foreground;
        TextArea.TextView.Redraw();
    }

    /// Colors each drawn line with its tokens.
    private sealed class TokenColorizer(TriggerCodeEditor editor) : DocumentColorizingTransformer
    {
        // The tokens of the lines seen, by their text (a line typed in is a new text; the cache is dropped when large).
        private readonly Dictionary<string, Native.TriggerToken[]> lines = new();

        protected override void ColorizeLine(DocumentLine line)
        {
            if (line.Length == 0) return;
            var text = CurrentContext.Document.GetText(line);
            if (!lines.TryGetValue(text, out var tokens))
            {
                if (lines.Count > 4000) lines.Clear();
                tokens = Native.TriggerTokens(text);
                lines[text] = tokens;
            }
            var palette = editor.Dark ? TriggerCodePalette.Dark : TriggerCodePalette.Light;
            foreach (var token in tokens)
            {
                var start = line.Offset + (int)token.Utf16Start;
                var end = start + (int)token.Utf16Length;
                if (end > line.EndOffset) break;
                var kind = (TriggerTokenKind)token.Kind;
                var brush = palette.Of(kind);
                if (brush == null) continue;
                ChangeLinePart(start, end, element =>
                {
                    element.TextRunProperties.SetForegroundBrush(brush);
                    if (kind == TriggerTokenKind.Keyword)
                    {
                        var typeface = element.TextRunProperties.Typeface;
                        element.TextRunProperties.SetTypeface(new Typeface(typeface.FontFamily, typeface.Style, FontWeights.Bold, typeface.Stretch));
                    }
                    if (kind == TriggerTokenKind.Error) element.TextRunProperties.SetTextDecorations(palette.ErrorUnderline);
                });
            }
        }
    }
}

/// The kinds of the core's tokens (EndEditorTriggerTokenKind in editor_core_c.h, the same numbers).
internal enum TriggerTokenKind : uint
{
    Keyword, Type, Event, Condition, Action, Function, PredefinedVariable, Variable, Text, Number, Comment, Operator, Punctuation, Error,
}

/// Visual Studio's code colors, light and dark, by token kind; operators and punctuation keep the text's color.
internal sealed class TriggerCodePalette
{
    public static readonly TriggerCodePalette Light = new(dark: false);
    public static readonly TriggerCodePalette Dark = new(dark: true);

    private readonly Dictionary<TriggerTokenKind, Brush> brushes = new();
    public readonly Brush LineNumber;
    public readonly TextDecorationCollection ErrorUnderline;

    private TriggerCodePalette(bool dark)
    {
        void Set(TriggerTokenKind kind, uint light, uint darkColor) => brushes[kind] = Frozen(dark ? darkColor : light);
        Set(TriggerTokenKind.Keyword, 0x0000FF, 0x569CD6);  // keyword
        Set(TriggerTokenKind.Type, 0x2B91AF, 0x4EC9B0);  // user type
        Set(TriggerTokenKind.Event, 0x8F08C4, 0xD8A0DF);  // control keyword
        Set(TriggerTokenKind.Condition, 0x74531F, 0xDCDCAA);  // function
        Set(TriggerTokenKind.Function, 0x74531F, 0xDCDCAA);
        Set(TriggerTokenKind.Action, 0x0451A5, 0x4FC1FF);  // constant
        Set(TriggerTokenKind.PredefinedVariable, 0x6F008A, 0xBEB7FF);  // macro
        Set(TriggerTokenKind.Variable, 0x1F377F, 0x9CDCFE);  // local variable
        Set(TriggerTokenKind.Text, 0xA31515, 0xD69D85);  // string
        Set(TriggerTokenKind.Number, 0x098658, 0xB5CEA8);  // number
        Set(TriggerTokenKind.Comment, 0x008000, 0x57A64A);  // comment
        Set(TriggerTokenKind.Error, 0xE51400, 0xF44747);  // error
        LineNumber = Frozen(dark ? 0x858585u : 0x237893u);
        var underline = new TextDecoration(TextDecorationLocation.Underline, new Pen(brushes[TriggerTokenKind.Error], 1), 1,
                                           TextDecorationUnit.FontRecommended, TextDecorationUnit.Pixel);
        ErrorUnderline = new TextDecorationCollection { underline };
        ErrorUnderline.Freeze();
    }

    public Brush? Of(TriggerTokenKind kind) => brushes.GetValueOrDefault(kind);

    private static Brush Frozen(uint rgb)
    {
        var brush = new SolidColorBrush(Color.FromRgb((byte)(rgb >> 16), (byte)(rgb >> 8), (byte)rgb));
        brush.Freeze();
        return brush;
    }
}
