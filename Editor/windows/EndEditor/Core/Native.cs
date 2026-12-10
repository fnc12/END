using System.Runtime.InteropServices;
using System.Text;

namespace EndEditor.Core;

/// The core's C ABI (Editor/core/include/end_editor/editor_core_c.h). Text is UTF-8 both ways.
internal static partial class Native
{
    private const string Dll = "end_editor_core_c";

    [LibraryImport(Dll, EntryPoint = "end_editor_get_version")]
    private static partial nint GetVersionRaw();

    [LibraryImport(Dll, EntryPoint = "end_editor_sqlite_version")]
    private static partial nint SqliteVersionRaw();

    [LibraryImport(Dll, EntryPoint = "end_editor_initialize", StringMarshalling = StringMarshalling.Utf8)]
    [return: MarshalAs(UnmanagedType.U1)]
    public static partial bool Initialize(string dbPath);

    [LibraryImport(Dll, EntryPoint = "end_editor_shutdown")]
    public static partial void Shutdown();

    [LibraryImport(Dll, EntryPoint = "end_editor_db_path")]
    private static partial nint DbPathRaw();

    [LibraryImport(Dll, EntryPoint = "end_editor_send", StringMarshalling = StringMarshalling.Utf8)]
    private static partial nint SendRaw(string command);

    [LibraryImport(Dll, EntryPoint = "end_editor_update")]
    public static partial void Update();

    [LibraryImport(Dll, EntryPoint = "end_editor_pending_work")]
    public static partial int PendingWork();

    /// The agent server's port (END_EDITOR_AGENT), 0 when it is off.
    [LibraryImport(Dll, EntryPoint = "end_editor_agent_port")]
    public static partial int AgentPort();

    /// A token of the trigger text form (EndEditorTriggerToken): its kind and place in UTF-8 bytes, UTF-16 units (a .NET
    /// string's) and characters.
    [StructLayout(LayoutKind.Sequential)]
    public struct TriggerToken
    {
        public uint Kind, ByteStart, ByteLength, Utf16Start, Utf16Length, CharacterStart, CharacterLength;
    }

    [LibraryImport(Dll, EntryPoint = "end_editor_trigger_tokens")]
    private static unsafe partial int TriggerTokensRaw(byte* text, int length, TriggerToken* tokens, int capacity);

    /// The tokens of a trigger text (end_editor_trigger_tokens): a pure function of the core, called on the UI thread.
    public static unsafe TriggerToken[] TriggerTokens(string text)
    {
        var bytes = Encoding.UTF8.GetBytes(text);
        if (bytes.Length == 0) return [];
        var tokens = new TriggerToken[Math.Max(16, bytes.Length / 2)];
        fixed (byte* textBytes = bytes)
        {
            int count;
            fixed (TriggerToken* buffer = tokens) count = TriggerTokensRaw(textBytes, bytes.Length, buffer, tokens.Length);
            if (count > tokens.Length)
            {
                tokens = new TriggerToken[count];
                fixed (TriggerToken* buffer = tokens) count = TriggerTokensRaw(textBytes, bytes.Length, buffer, tokens.Length);
            }
            Array.Resize(ref tokens, Math.Min(count, tokens.Length));
        }
        return tokens;
    }

    public static string Version => Marshal.PtrToStringUTF8(GetVersionRaw()) ?? "";
    /// The pinned SQLite release the core is built with (cmake/sqlite.cmake).
    public static string SqliteVersion => Marshal.PtrToStringUTF8(SqliteVersionRaw()) ?? "";
    public static string DbPath => Marshal.PtrToStringUTF8(DbPathRaw()) ?? "";

    /// "" when accepted, else "error:<code>".
    public static string Send(string command) => Marshal.PtrToStringUTF8(SendRaw(command)) ?? "";
}
