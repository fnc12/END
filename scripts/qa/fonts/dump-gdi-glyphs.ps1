# Draws the glyphs of the game's fonts with GDI on Windows as FontCharsClass::Create_GDI_Font and Store_GDI_Char do
# (Core/Libraries/Source/WWVegas/WW3D2/render2dsentence.cpp) and writes one text file per font and size: a header line
# with the font's metrics, then per character "<code> <cell width> <advance> <coverage as hex, one byte per pixel>".
# make-gdi-font-references.py turns these files into Tests/Engine/data/gdi-fonts.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File dump-gdi-glyphs.ps1 -OutDir <folder>
#
# The characters: ASCII 32-126, Russian (U+0410-U+044F, U+0401, U+0451) and the multiplication sign. The fonts and
# sizes: those of data/gdi-fonts (the sizes the game asks for at 1920x1080 and around them).
param([Parameter(Mandatory = $true)][string]$OutDir)
$src = @"
using System;
using System.IO;
using System.Text;
using System.Runtime.InteropServices;
public static class GdiDump {
  [StructLayout(LayoutKind.Sequential, CharSet=CharSet.Unicode)]
  public struct TEXTMETRICW { public int tmHeight, tmAscent, tmDescent, tmInternalLeading, tmExternalLeading, tmAveCharWidth, tmMaxCharWidth, tmWeight, tmOverhang, tmDigitizedAspectX, tmDigitizedAspectY; public char tmFirstChar, tmLastChar, tmDefaultChar, tmBreakChar; public byte tmItalic, tmUnderlined, tmStruckOut, tmPitchAndFamily, tmCharSet; }
  [StructLayout(LayoutKind.Sequential)] public struct SIZE { public int cx, cy; }
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int l, t, r, b; }
  [StructLayout(LayoutKind.Sequential)] public struct BITMAPINFOHEADER { public int biSize, biWidth, biHeight; public short biPlanes, biBitCount; public int biCompression, biSizeImage, biXPelsPerMeter, biYPelsPerMeter, biClrUsed, biClrImportant; }
  [DllImport("gdi32.dll", CharSet=CharSet.Ansi)] static extern IntPtr CreateFontA(int h, int w, int esc, int ori, int weight, uint italic, uint underline, uint strike, uint charset, uint outPrec, uint clipPrec, uint quality, uint pitch, string face);
  [DllImport("user32.dll")] static extern IntPtr GetDC(IntPtr hwnd);
  [DllImport("user32.dll")] static extern int ReleaseDC(IntPtr hwnd, IntPtr dc);
  [DllImport("gdi32.dll")] static extern IntPtr CreateCompatibleDC(IntPtr dc);
  [DllImport("gdi32.dll")] static extern IntPtr SelectObject(IntPtr dc, IntPtr obj);
  [DllImport("gdi32.dll")] static extern bool DeleteObject(IntPtr obj);
  [DllImport("gdi32.dll")] static extern bool DeleteDC(IntPtr dc);
  [DllImport("gdi32.dll", CharSet=CharSet.Unicode)] static extern bool GetTextMetricsW(IntPtr dc, out TEXTMETRICW tm);
  [DllImport("gdi32.dll", CharSet=CharSet.Unicode)] static extern int GetTextFaceW(IntPtr dc, int n, StringBuilder sb);
  [DllImport("gdi32.dll")] static extern IntPtr CreateDIBSection(IntPtr dc, ref BITMAPINFOHEADER bi, uint usage, out IntPtr bits, IntPtr sec, uint off);
  [DllImport("gdi32.dll")] static extern uint SetBkColor(IntPtr dc, uint c);
  [DllImport("gdi32.dll")] static extern uint SetTextColor(IntPtr dc, uint c);
  [DllImport("gdi32.dll", CharSet=CharSet.Unicode)] static extern bool ExtTextOutW(IntPtr dc, int x, int y, uint opts, ref RECT r, string s, uint n, IntPtr dx);
  [DllImport("gdi32.dll", CharSet=CharSet.Unicode)] static extern bool GetTextExtentPoint32W(IntPtr dc, string s, int n, out SIZE sz);
  [DllImport("kernel32.dll")] static extern int MulDiv(int a, int b, int c);

  public static void Dump(string face, int pointSize, bool bold, string chars, string outPath) {
    IntPtr screen = GetDC(IntPtr.Zero);
    bool doingGenerals = false;
    if (face == "Generals") { face = "Arial"; doingGenerals = true; }
    int fontHeight = -MulDiv(pointSize, 96, 72);
    int fontWidth = 0;
    if (doingGenerals) { fontWidth = (int)(-fontHeight * 0.40f); }
    int overlap = (-fontHeight) / 8; if (overlap < 0) overlap = 0; if (overlap > 4) overlap = 4;
    IntPtr font = CreateFontA(fontHeight, fontWidth, 0, 0, bold ? 700 : 400, 0, 0, 0, 1, 0, 0, 4 /*ANTIALIASED_QUALITY*/, 2 /*VARIABLE_PITCH*/, face);
    IntPtr dc = CreateCompatibleDC(screen);
    IntPtr oldFont = SelectObject(dc, font);
    TEXTMETRICW tm; GetTextMetricsW(dc, out tm);
    StringBuilder sb = new StringBuilder(64); GetTextFaceW(dc, 64, sb);
    int charHeight = tm.tmHeight;
    int overhang = doingGenerals ? 0 : tm.tmOverhang;
    int bw = tm.tmMaxCharWidth + Math.Max(tm.tmOverhang, 0) + overlap + 1;
    int maxExt = pointSize * 4 + 8; int minW = pointSize * 2;
    bw = Math.Min(Math.Max(bw, minW), maxExt);
    charHeight = Math.Min(Math.Max(charHeight, 1), maxExt);
    int bh = charHeight;
    BITMAPINFOHEADER bi = new BITMAPINFOHEADER();
    bi.biSize = Marshal.SizeOf(typeof(BITMAPINFOHEADER)); bi.biWidth = bw; bi.biHeight = -bh; bi.biPlanes = 1; bi.biBitCount = 24;
    int stride = ((bw * 3) + 3) & ~3; bi.biSizeImage = stride * bh;
    IntPtr bits; IntPtr bmp = CreateDIBSection(screen, ref bi, 0, out bits, IntPtr.Zero, 0);
    ReleaseDC(IntPtr.Zero, screen);
    IntPtr oldBmp = SelectObject(dc, bmp);
    SetBkColor(dc, 0); SetTextColor(dc, 0xFFFFFF);
    using (var w = new StreamWriter(outPath)) {
      w.WriteLine("font {0}|{1}|{2}|{3}|face={4}|tmHeight={5}|tmAscent={6}|tmDescent={7}|tmMaxCharWidth={8}|tmAveCharWidth={9}|tmOverhang={10}|overlap={11}|charHeight={12}|bitmapWidth={13}",
        doingGenerals ? "Generals" : face, pointSize, bold ? 1 : 0, fontHeight, sb.ToString(), tm.tmHeight, tm.tmAscent, tm.tmDescent, tm.tmMaxCharWidth, tm.tmAveCharWidth, overhang, overlap, charHeight, bw);
      byte[] buf = new byte[stride * bh];
      foreach (char ch in chars) {
        RECT r = new RECT(); r.r = bw; r.b = bh;
        int xo = ch == 'W' ? 1 : 0;
        string s = ch.ToString();
        ExtTextOutW(dc, xo, 0, 2 /*ETO_OPAQUE*/, ref r, s, 1, IntPtr.Zero);
        SIZE sz; GetTextExtentPoint32W(dc, s, 1, out sz);
        int cx = sz.cx + overlap + xo; int cy = sz.cy;
        cx = Math.Min(Math.Max(cx, 0), bw); cy = Math.Min(Math.Max(cy, 0), bh);
        Marshal.Copy(bits, buf, 0, buf.Length);
        StringBuilder hex = new StringBuilder();
        for (int row = 0; row < charHeight; row++) for (int col = 0; col < cx; col++) {
          byte v = row < cy ? buf[row * stride + col * 3] : (byte)0; hex.Append(v.ToString("x2")); }
        w.WriteLine("{0} {1} {2} {3}", (int)ch, cx, sz.cx, hex.ToString());
      }
    }
    SelectObject(dc, oldBmp); DeleteObject(bmp); SelectObject(dc, oldFont); DeleteObject(font); DeleteDC(dc);
  }
}
"@
Add-Type -TypeDefinition $src -Language CSharp
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$chars = ""
for ($c = 32; $c -le 126; $c++) { $chars += [char]$c }
for ($c = 0x410; $c -le 0x44F; $c++) { $chars += [char]$c }
$chars += [char]0x401; $chars += [char]0x451; $chars += [char]0xD7
$specs = @(
  @("Arial", @(8, 9, 10, 11, 12, 13, 14, 15, 16, 19, 20, 24)),
  @("Generals", @(8, 9, 10, 11, 12, 13, 14, 15, 16, 20, 29)),
  @("Tahoma", @(8, 9, 10, 11, 12, 13, 14, 15, 16))
)
foreach ($spec in $specs) {
  foreach ($bold in @($false, $true)) {
    foreach ($p in $spec[1]) {
      $name = $spec[0] + "_" + $p + "_" + ([int]$bold) + ".txt"
      [GdiDump]::Dump($spec[0], $p, $bold, $chars, (Join-Path $OutDir $name))
    }
  }
}
