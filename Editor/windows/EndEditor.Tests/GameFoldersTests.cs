using EndEditor.Core;
using Xunit;

namespace EndEditor.Tests;

/// Where a first start finds Zero Hour: END's own Settings.ini, which the game writes when it found the folder or the
/// player showed it (Core/GameEngine/Include/Common/GameDataSettings.h).
public class GameFoldersTests
{
    [Fact]
    public void TheZeroHourPathOfTheGameDataSection() =>
        Assert.Equal(@"D:\Games\Zero Hour", GameFolders.ZeroHourPathInSettings("[GameData]\r\nZeroHourPath=D:\\Games\\Zero Hour\r\n"));

    [Fact]
    public void SectionAndKeyInAnyCase() =>
        Assert.Equal("C:\\ZH", GameFolders.ZeroHourPathInSettings("[Other]\nZeroHourPath=C:\\X\n[ gamedata ]\n zerohourpath = C:\\ZH \n"));

    [Theory]
    [InlineData("")]
    [InlineData("[Other]\nZeroHourPath=C:\\X\n")]
    [InlineData("[GameData]\nZeroHourPath=\n")]
    public void NoPath(string text) => Assert.Null(GameFolders.ZeroHourPathInSettings(text));

    [Fact]
    public void ARememberedFolderCountsOnlyWithTheGamesArchives()
    {
        var folder = Path.Combine(Path.GetTempPath(), "end-editor-tests-" + Guid.NewGuid().ToString("N"));
        try
        {
            var game = Path.Combine(folder, "Zero Hour");
            Directory.CreateDirectory(game);
            var settings = Path.Combine(folder, "Settings.ini");
            File.WriteAllText(settings, "[GameData]\nZeroHourPath=" + game + "\n");
            Assert.Null(GameFolders.RememberedGameDir(settings));
            File.WriteAllText(Path.Combine(game, "INIZH.big"), "");
            Assert.Equal(game, GameFolders.RememberedGameDir(settings));
            Assert.Null(GameFolders.RememberedGameDir(Path.Combine(folder, "missing.ini")));
        }
        finally
        {
            Directory.Delete(folder, true);
        }
    }

    [Fact]
    public void SteamsZeroHourBringsTheBaseGameInsideIt()
    {
        var folder = Path.Combine(Path.GetTempPath(), "end-editor-tests-" + Guid.NewGuid().ToString("N"));
        try
        {
            var inside = Path.Combine(folder, "Zero Hour", "ZH_Generals");
            Directory.CreateDirectory(inside);
            File.WriteAllText(Path.Combine(inside, "INI.big"), "");
            Directory.CreateDirectory(Path.Combine(folder, "Generals"));
            File.WriteAllText(Path.Combine(folder, "Generals", "INI.big"), "");
            Assert.Equal(inside, GameFolders.BaseGameDir(Path.Combine(folder, "Zero Hour"), null));
        }
        finally
        {
            Directory.Delete(folder, true);
        }
    }
}
