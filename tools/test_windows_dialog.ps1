# SPDX-License-Identifier: GPL-2.0-or-later
# Starts DeSmuME, opens Config > HD Texture Packs..., applies a folder and runs a Lua script. Needs no game,
# but needs lua51.dll next to the program.
param([Parameter(Mandatory)][string]$Exe, [string]$Screenshot = "texture-dialog.png")
$ErrorActionPreference = "Stop"
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @"
using System; using System.Collections.Generic; using System.Drawing; using System.Runtime.InteropServices; using System.Text;
public static class Win {
  delegate bool EnumProc(IntPtr h, IntPtr p);
  public struct RECT { public int L, T, R, B; }
  [DllImport("user32")] static extern bool EnumWindows(EnumProc f, IntPtr p);
  [DllImport("user32")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32")] static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32", CharSet=CharSet.Unicode)] static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
  [DllImport("user32", CharSet=CharSet.Unicode)] static extern int GetMenuStringW(IntPtr m, uint i, StringBuilder s, int n, uint f);
  [DllImport("user32", CharSet=CharSet.Unicode)] static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, string l);
  [DllImport("user32", CharSet=CharSet.Unicode, EntryPoint="SendMessageW")] static extern IntPtr GetTextW(IntPtr h, uint m, IntPtr w, StringBuilder l);
  [DllImport("user32", EntryPoint="SendMessageW")] public static extern IntPtr Send(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32", EntryPoint="PostMessageW")] public static extern bool Post(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32")] public static extern IntPtr GetMenu(IntPtr h);
  [DllImport("user32")] public static extern IntPtr GetSubMenu(IntPtr m, int i);
  [DllImport("user32")] public static extern int GetMenuItemCount(IntPtr m);
  [DllImport("user32")] public static extern uint GetMenuItemID(IntPtr m, int i);
  [DllImport("user32")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
  [DllImport("user32")] static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32")] static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
  public static IntPtr[] Windows(uint pid, string cls) {
    var found = new List<IntPtr>();
    EnumWindows((h, p) => { uint o; GetWindowThreadProcessId(h, out o); var s = new StringBuilder(99); GetClassNameW(h, s, 99);
      if (o == pid && s.ToString() == cls && IsWindowVisible(h)) found.Add(h); return true; }, IntPtr.Zero);
    return found.ToArray();
  }
  public static string MenuText(IntPtr m, int i) { var s = new StringBuilder(200); GetMenuStringW(m, (uint)i, s, 200, 0x400); return s.ToString(); }
  public static string Text(IntPtr h) { var s = new StringBuilder(2000); GetTextW(h, 0x0D, (IntPtr)2000, s); return s.ToString(); }
  public static void SetText(IntPtr h, string t) { SendMessageW(h, 0x0C, IntPtr.Zero, t); }
  public static void Save(IntPtr h, string file) {
    RECT r; GetWindowRect(h, out r);
    using (var b = new Bitmap(r.R - r.L, r.B - r.T)) { using (var g = Graphics.FromImage(b)) { var dc = g.GetHdc(); PrintWindow(h, dc, 2); g.ReleaseHdc(dc); } b.Save(file); }
  }
}
"@
function Check($ok, $what) { if (!$ok) { throw "FAILED: $what" }; Write-Host "ok: $what" }
function WaitFor($what, [scriptblock]$get) {
  for ($i = 0; $i -lt 100; $i++) { $r = & $get; if ($r) { return $r }; Start-Sleep -Milliseconds 200 }
  throw "FAILED: timed out waiting for $what"
}
# Message boxes, for example about missing sound hardware, would block the main window.
function Dialog([string]$title) {
  foreach ($h in [Win]::Windows($p.Id, "#32770")) {
    $t = [Win]::Text($h)
    if ($t -eq $title) { return $h }
    Write-Host "closing message: $t"; [void][Win]::Post($h, 0x10, 0, 0)
  }
}
$enable = 4310; $path = 4311; $status = 4316; $command = 40182; $title = "HD Texture Packs"
$newLua = 318; $luaOutput = 309; $luaPath = 310
$script = Join-Path ([IO.Path]::GetTempPath()) "desmume-test.lua"
$pack = Join-Path ([IO.Path]::GetTempPath()) ("pack J" + [char]0xFC + "rgen " + [char]0x30C6)
[void](New-Item -ItemType Directory -Force $pack)
$p = Start-Process $Exe -PassThru
try {
  $main = WaitFor "the main window" { [void](Dialog $title); [Win]::Windows($p.Id, "DeSmuME") | Select-Object -First 1 }
  $menu = WaitFor "the menu" { $m = [Win]::GetMenu($main); if ($m -ne 0) { $m } }
  $names = @(); $before = $null; $after = $null; $entry = $null
  for ($i = 0; $i -lt [Win]::GetMenuItemCount($menu); $i++) {
    $sub = [Win]::GetSubMenu($menu, $i)
    for ($j = 0; $j -lt [Win]::GetMenuItemCount($sub); $j++) {
      if ([Win]::GetMenuItemID($sub, $j) -eq $command) {
        $names += [Win]::MenuText($menu, $i); $entry = [Win]::MenuText($sub, $j)
        $before = [Win]::MenuText($sub, $j - 1); $after = [Win]::MenuText($sub, $j + 1)
      }
    }
  }
  Check ($names.Count -eq 1 -and $names[0] -eq "&Config") "the item is in the Config menu once ($entry)"
  Check ($before -eq "&3D Settings" -and $after -eq "&Sound Settings") "it lies between 3D Settings and Sound Settings"
  $open = { [void][Win]::Post($main, 0x111, $command, 0); WaitFor "the texture pack window" { Dialog $title } }

  $d = & $open
  Check ([Win]::Send([Win]::GetDlgItem($d, $enable), 0xF0, 0, 0) -eq 0) "no pack is enabled at first"
  [void][Win]::Send([Win]::GetDlgItem($d, $enable), 0xF1, 1, 0)
  [Win]::SetText([Win]::GetDlgItem($d, $path), "$pack-missing")
  [void][Win]::Send($d, 0x111, 1, [Win]::GetDlgItem($d, 1))
  $text = [Win]::Text([Win]::GetDlgItem($d, $status))
  Check ($text -like "Error: Choose an existing pack folder*") "a missing folder is refused"
  [Win]::SetText([Win]::GetDlgItem($d, $path), $pack)
  [Win]::Save($d, $Screenshot)
  [void][Win]::Send($d, 0x111, 1, [Win]::GetDlgItem($d, 1))
  [void](WaitFor "the window to close" { !(Dialog $title) })

  $d = & $open
  Check ([Win]::Text([Win]::GetDlgItem($d, $path)) -eq $pack) "the folder with non-ASCII letters is kept"
  Check ([Win]::Send([Win]::GetDlgItem($d, $enable), 0xF0, 0, 0) -eq 1) "the pack is enabled"
  Check ([Win]::Text([Win]::GetDlgItem($d, $status)) -like "*Reload pending*") "the reload waits for the next frame"

  [void][Win]::Post($d, 0x111, 2, 0)
  [void](WaitFor "the window to close" { !(Dialog $title) })
  Set-Content -Encoding Ascii $script 'print("lua " .. string.format("%d", 6 * 7) .. " " .. type(gui.box))'
  [void][Win]::Post($main, 0x111, $newLua, 0)
  $d = WaitFor "the Lua window" { Dialog "Lua Script" }
  [Win]::SetText([Win]::GetDlgItem($d, $luaPath), $script)
  # Entering an existing file starts it and puts its name in the title.
  [void](WaitFor "the output of the Lua script" { [void](Dialog (Split-Path -Leaf $script)); [Win]::Text([Win]::GetDlgItem($d, $luaOutput)) -like "*lua 42 function*" })
  Write-Host "ok: a Lua script runs"
  Check (!$p.HasExited) "DeSmuME still runs"
} finally {
  if (!$p.HasExited) { $p.Kill() }
  Remove-Item $pack
  Remove-Item -ErrorAction SilentlyContinue $script
}
