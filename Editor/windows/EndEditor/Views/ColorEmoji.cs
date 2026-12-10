using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using Vortice.DCommon;
using Vortice.Direct2D1;
using Vortice.DirectWrite;
using Vortice.DXGI;
using Vortice.Mathematics;
using Vortice.WIC;

namespace EndEditor.Views;

/// An emoji in color. WPF's text has no color fonts (an emoji in a TextBlock is a one-color outline), so the emoji is
/// drawn by Direct2D with DirectWrite's color glyphs (Segoe UI Emoji) into a bitmap, once per emoji, and shown as an
/// image of the text's size, centered on the text's line. Drawn at three times its size: sharp up to 300% scaling.
internal static class ColorEmoji
{
    private const int Oversampling = 3;
    private static readonly Dictionary<(string, int), BitmapSource> drawn = new();

    /// An image of the emoji, size device-independent pixels square (about the text's font size).
    public static Image Of(string emoji, double size)
    {
        var image = new Image
        {
            Width = size, Height = size, Stretch = Stretch.Uniform, VerticalAlignment = VerticalAlignment.Center,
            Source = Bitmap(emoji, (int)Math.Ceiling(size * Oversampling)),
        };
        RenderOptions.SetBitmapScalingMode(image, BitmapScalingMode.HighQuality);
        return image;
    }

    private static BitmapSource? Bitmap(string emoji, int pixels)
    {
        if (drawn.TryGetValue((emoji, pixels), out var cached)) return cached;
        try
        {
            using var imaging = new IWICImagingFactory();
            using var bitmap = imaging.CreateBitmap((uint)pixels, (uint)pixels, Vortice.WIC.PixelFormat.Format32bppPBGRA,
                                                    BitmapCreateCacheOption.CacheOnLoad);
            using var factory = D2D1.D2D1CreateFactory<ID2D1Factory>();
            var properties = new RenderTargetProperties(new Vortice.DCommon.PixelFormat(Format.B8G8R8A8_UNorm, Vortice.DCommon.AlphaMode.Premultiplied));
            using var target = factory.CreateWicBitmapRenderTarget(bitmap, properties);
            using var write = DWrite.DWriteCreateFactory<IDWriteFactory>();
            // The emoji's ink is about 0.8 of the font size: it fills the square.
            using var format = write.CreateTextFormat("Segoe UI Emoji", Vortice.DirectWrite.FontWeight.Normal,
                                                      Vortice.DirectWrite.FontStyle.Normal, Vortice.DirectWrite.FontStretch.Normal,
                                                      pixels * 0.78f);
            format.TextAlignment = Vortice.DirectWrite.TextAlignment.Center;
            format.ParagraphAlignment = ParagraphAlignment.Center;
            using var brush = target.CreateSolidColorBrush(new Color4(0f, 0f, 0f, 1f));
            target.BeginDraw();
            target.Clear(new Color4(0f, 0f, 0f, 0f));
            target.DrawText(emoji, format, new Vortice.Mathematics.Rect(0, 0, pixels, pixels), brush, DrawTextOptions.EnableColorFont);
            target.EndDraw();
            var stride = pixels * 4;
            var pixelBytes = new byte[stride * pixels];
            bitmap.CopyPixels((uint)stride, pixelBytes);
            var source = BitmapSource.Create(pixels, pixels, 96, 96, PixelFormats.Pbgra32, null, pixelBytes, stride);
            source.Freeze();
            drawn[(emoji, pixels)] = source;
            return source;
        }
        catch (Exception)
        {
            // No Direct2D (a remote session without it): no icon rather than no panel.
            return null;
        }
    }
}
