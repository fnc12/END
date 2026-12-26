using System.Windows.Controls;
using EndEditor.Core;

namespace EndEditor.Views;

/// The inspector's "For side" pop-up: the selected objects' objectForSide property. An object of a start position
/// is made in the game only for a player of that side; "Every side" removes the property.
public sealed class ObjectForSideChoice : ContentControl
{
    /// The value when the selected objects are for different sides.
    private const string SeveralSides = "\u0001several";

    public ObjectForSideChoice(EditorModel editor, IReadOnlyList<MapObjectItem> objects)
    {
        var first = objects[0];
        var sameSide = objects.All(o => o.Side == first.Side);
        var sides = new List<(string, string)>();
        if (!sameSide) sides.Add(("Several", SeveralSides));
        sides.Add(("Every side", ""));
        sides.AddRange(editor.SideChoices().Select(side => (side, side)));
        Content = Ui.Choice(sides, sameSide ? first.Side : SeveralSides, side =>
        {
            if (side.Length == 0) editor.Send(CommandText.Of("selection.unset", "objectForSide"));
            else if (side != SeveralSides) editor.Send(CommandText.Of("selection.property", "objectForSide", "string", side));
        }, "inspector.forSide").Tip("An object of a start position is made in the game only when the player who starts there " +
                                    "is of this side; Every side: always");
    }
}
