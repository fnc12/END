using System.IO;
using System.Runtime.InteropServices;
using SQLitePCL;

namespace EndEditor.Core;

/// The store is read with the project's pinned SQLite (cmake/sqlite.cmake): end_sqlite3.dll, built by the
/// core's CMake from the same amalgamation and with the same options as the SQLite inside
/// end_editor_core_c.dll, and shipped next to it. From NuGet come only the ADO layer
/// (Microsoft.Data.Sqlite.Core) and SQLitePCLRaw's dynamic provider, which calls the functions of the
/// library handed to it; no e_sqlite3 bundle is referenced, so the app has no other SQLite to load.
internal static class PinnedSqlite
{
    public const string LibraryName = "end_sqlite3";

    /// The version read from the loaded library (set by Use).
    public static string Linked { get; private set; } = "";

    /// Call before the first SqliteConnection: loads end_sqlite3.dll by its full path next to the app,
    /// binds SQLitePCLRaw to it and checks it is the core's pinned release; throws otherwise.
    public static void Use()
    {
        var path = Path.Combine(AppContext.BaseDirectory, LibraryName + ".dll");
        var library = NativeLibrary.Load(path);
        SQLite3Provider_dynamic_cdecl.Setup(LibraryName, new Exports(library));
        raw.SetProvider(new SQLite3Provider_dynamic_cdecl());
        Linked = raw.sqlite3_libversion().utf8_to_string();
        var pinned = Native.SqliteVersion;
        if (Linked != pinned || raw.sqlite3_compileoption_used("OMIT_LOAD_EXTENSION") != 1)
            throw new InvalidOperationException(
                $"SQLite {Linked} loaded from {path}, the pinned build is {pinned} (cmake/sqlite.cmake)");
    }

    private sealed class Exports(nint library) : IGetFunctionPointer
    {
        public nint GetFunctionPointer(string name) => NativeLibrary.TryGetExport(library, name, out var address) ? address : 0;
    }
}
