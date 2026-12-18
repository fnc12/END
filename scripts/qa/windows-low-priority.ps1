# Lowers the CPU, I/O and memory priority of a process, so a test run on a machine someone is using (the gaming PC's
# CI runner) never makes their game stutter. Dot-source it, then:
#   Set-LowPriority -Id $process.Id        # one process (a game started by a test script)
#   Set-LowPriority -Id $PID -Parent       # the calling shell's parent (the runner's Runner.Worker for a CI step)
# CPU: the Idle priority class (Windows gives the children of an Idle or BelowNormal process the same class, so
# everything a lowered process starts afterwards is lowered too). I/O: "low" (NtSetInformationProcess,
# ProcessIoPriority; children inherit it), below the game's "normal". Not "very low" (background mode's): Windows
# throttles very low I/O even on an idle disk: the official maps job took over an hour for what takes minutes at low
# I/O (Bay of Pigs on the gaming PC, 18/12/2026: 13.8 minutes at very low, 3.9 at low, 4.2 with only the CPU lowered).
# Memory: MEMORY_PRIORITY_VERY_LOW (SetProcessInformation, ProcessMemoryPriority): its pages leave memory first.
# Failures only warn: a test must not fail because the priority could not be lowered.

if (-not ('EndLowPriority' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;

public static class EndLowPriority
{
    [StructLayout(LayoutKind.Sequential)]
    struct MemoryPriorityInformation { public uint MemoryPriority; }

    [DllImport("ntdll.dll")]
    static extern int NtSetInformationProcess(IntPtr process, int informationClass, ref int information, int length);

    [DllImport("kernel32.dll", SetLastError = true)]
    static extern bool SetProcessInformation(IntPtr process, int informationClass, ref MemoryPriorityInformation information, int size);

    const int ProcessIoPriority = 33;
    const int IoPriorityLow = 1;
    const int ProcessMemoryPriority = 0;
    const uint MemoryPriorityVeryLow = 1;

    // An empty string when both were set, otherwise what failed.
    public static string Lower(IntPtr process)
    {
        string problems = "";
        int ioPriority = IoPriorityLow;
        int status = NtSetInformationProcess(process, ProcessIoPriority, ref ioPriority, sizeof(int));
        if (status != 0)
            problems += String.Format("I/O priority: NTSTATUS 0x{0:X8}. ", status);
        MemoryPriorityInformation memory = new MemoryPriorityInformation { MemoryPriority = MemoryPriorityVeryLow };
        if (!SetProcessInformation(process, ProcessMemoryPriority, ref memory, Marshal.SizeOf(memory)))
            problems += String.Format("memory priority: error {0}. ", Marshal.GetLastWin32Error());
        return problems;
    }
}
'@
}

function Set-LowPriority([int]$Id, [switch]$Parent) {
    try {
        if ($Parent) {
            $Id = (Get-CimInstance Win32_Process -Filter "ProcessId = $Id").ParentProcessId
        }
        $process = Get-Process -Id $Id -ErrorAction Stop
        $process.PriorityClass = [Diagnostics.ProcessPriorityClass]::Idle
        $problems = [EndLowPriority]::Lower($process.Handle)
        if ($problems) { Write-Warning "Set-LowPriority $($process.ProcessName) ($Id): $problems" }
    } catch {
        Write-Warning "Set-LowPriority ${Id}: $($_.Exception.Message)"
    }
}
