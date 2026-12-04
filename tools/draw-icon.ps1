<#
Draws the mod manager's icon, launcher\ModManager.ico: a gold ring on a dark tile in the
window's own colors, with a line of runes on its band from 64 px up. The runes are invented for
the icon; nothing in it comes from the game. This script is the icon's source: change it and
run it again to redraw the icon, then rebuild. -Preview also writes a sheet of every size.

    powershell -File tools/draw-icon.ps1
    powershell -File tools/draw-icon.ps1 -Preview build\icon-preview.png

Needs Windows PowerShell 5.1 (or PowerShell 7 on Windows): the renderer below is C# compiled
with Add-Type. It works out every pixel from the shapes, 8 x 8 samples a pixel, in linear light.
#>
param([string]$Preview)
$ErrorActionPreference = 'Stop'

Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.IO;

public static class IconArt
{
    /* A color in linear light. */
    struct Col
    {
        public double R, G, B;
        public Col(double r, double g, double b) { R = r; G = g; B = b; }
        public static Col Hex(int h) { return new Col(Lin((h >> 16) & 255), Lin((h >> 8) & 255), Lin(h & 255)); }
        public static Col operator +(Col a, Col b) { return new Col(a.R + b.R, a.G + b.G, a.B + b.B); }
        public static Col operator *(Col a, double k) { return new Col(a.R * k, a.G * k, a.B * k); }
        public static Col Mix(Col a, Col b, double t) { return a * (1 - t) + b * t; }
    }

    static double Lin(int c)
    {
        double v = c / 255.0;
        return v <= 0.04045 ? v / 12.92 : Math.Pow((v + 0.055) / 1.055, 2.4);
    }

    static int Srgb(double v)
    {
        v = v < 0 ? 0 : v > 1 ? 1 : v;
        v = v <= 0.0031308 ? v * 12.92 : 1.055 * Math.Pow(v, 1 / 2.4) - 0.055;
        return (int)Math.Round(v * 255);
    }

    static double Clamp(double v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

    static double Smooth(double e0, double e1, double x)
    {
        double t = Clamp((x - e0) / (e1 - e0));
        return t * t * (3 - 2 * t);
    }

    /* The window's colors (launcher/ui.c): the sidebar's top and bottom, the frame's gold. */
    static readonly Col TileTop = Col.Hex(0x1A2029), TileBottom = Col.Hex(0x0A0C10);
    static readonly Col Frame = Col.Hex(0x5A4A2E);
    static readonly Col Ember = Col.Hex(0x8A3410);
    /* A rune is cut dark into the gold, with a fiery glow around it. */
    static readonly Col RuneCore = Col.Hex(0x4A1606), RuneGlow = Col.Hex(0xFF7A1E);

    /* Polished gold: a brightness from 0 to 1 is mapped through these stops. */
    static readonly double[] GoldAt = { 0, 0.22, 0.45, 0.68, 0.86, 1 };
    static readonly Col[] GoldStop = {
        Col.Hex(0x24170A), Col.Hex(0x664414), Col.Hex(0xB8892E), Col.Hex(0xE6C068),
        Col.Hex(0xF8E6AE), Col.Hex(0xFFFBEA) };

    static Col Gold(double b)
    {
        b = Clamp(b);
        for (int i = 1; i < GoldAt.Length; i++)
            if (b <= GoldAt[i])
                return Col.Mix(GoldStop[i - 1], GoldStop[i], (b - GoldAt[i - 1]) / (GoldAt[i] - GoldAt[i - 1]));
        return GoldStop[GoldStop.Length - 1];
    }

    /* The runes, invented for the icon: strokes in a box 0.6 wide and 1 high, y up. */
    static readonly double[][] Runes = {
        new double[] { 0, -.5, 0, .5,   0, .32, .26, .06,   .26, .06, 0, -.2 },
        new double[] { -.2, -.5, -.2, .5,   .2, -.5, .2, .5,   -.2, .34, .2, -.34 },
        new double[] { 0, -.5, 0, .5,   -.26, .22, 0, .5,   0, .5, .26, .22 },
        new double[] { 0, -.5, 0, .04,   0, .04, .2, .27,   .2, .27, 0, .5,   0, .5, -.2, .27,   -.2, .27, 0, .04 },
        new double[] { -.24, -.5, .24, .14,   .24, -.5, -.24, .14,   -.24, .44, .24, .44 },
        new double[] { 0, -.5, 0, .5,   0, .42, -.24, .18,   0, .02, -.24, -.22 },
        new double[] { -.22, .5, .22, .17,   .22, .17, -.22, -.17,   -.22, -.17, .22, -.5 },
        new double[] { 0, -.5, 0, .5,   -.25, .02, .25, .3 },
    };

    static double SegmentDistance(double px, double py, double ax, double ay, double bx, double by)
    {
        double vx = bx - ax, vy = by - ay, wx = px - ax, wy = py - ay;
        double t = Clamp((wx * vx + wy * vy) / (vx * vx + vy * vy));
        double dx = wx - vx * t, dy = wy - vy * t;
        return Math.Sqrt(dx * dx + dy * dy);
    }

    static double RuneDistance(int rune, double x, double y)
    {
        double[] s = Runes[rune];
        double best = 9;
        for (int i = 0; i < s.Length; i += 4)
            best = Math.Min(best, SegmentDistance(x, y, s[i], s[i + 1], s[i + 2], s[i + 3]));
        return best;
    }

    /* What each size draws. Sizes are in pixels of that size. */
    class Look
    {
        public double Size, Margin, Corner, Border, Outer, Inner, Glow, Shadow;
        public bool Runes;
    }

    static Look For(int size)
    {
        Look k = new Look();
        k.Size = size;
        k.Margin = Math.Floor(size / 32.0);
        k.Corner = (size - 2 * k.Margin) * 0.2;
        k.Border = Math.Max(1, size / 64.0);
        k.Outer = size * 0.37;
        k.Inner = size * 0.235;
        k.Glow = 1;
        k.Shadow = size >= 32 ? 1 : 0;
        k.Runes = size >= 128;
        if (size <= 16) { k.Outer = 6.3; k.Inner = 3.4; }
        else if (size <= 24) { k.Outer = 9.2; k.Inner = 5.2; }
        return k;
    }

    /* The color of one sample at (x, y), and its coverage. */
    static Col Shade(Look k, double x, double y, out double alpha)
    {
        double s = k.Size, c = s / 2;

        /* The tile: a rounded square; edge < 0 inside. */
        double half = s / 2 - k.Margin;
        double qx = Math.Abs(x - c) - (half - k.Corner), qy = Math.Abs(y - c) - (half - k.Corner);
        double ox = Math.Max(qx, 0), oy = Math.Max(qy, 0);
        double edge = Math.Sqrt(ox * ox + oy * oy) + Math.Min(Math.Max(qx, qy), 0) - k.Corner;
        alpha = edge < 0 ? 1 : 0;
        if (alpha == 0)
            return new Col(0, 0, 0);

        Col col = Col.Mix(TileTop, TileBottom, Clamp((y - k.Margin) / (s - 2 * k.Margin)));
        double dx = x - c, dy = y - c, d = Math.Sqrt(dx * dx + dy * dy);
        double rc = (k.Outer + k.Inner) / 2, w = (k.Outer - k.Inner) / 2;

        /* An ember glow in the ring and faintly around it. */
        double g = Math.Exp(-Math.Pow(d / (k.Inner * 0.75), 2)) * 0.12 + Math.Exp(-Math.Pow(d / (k.Outer * 1.3), 2)) * 0.04;
        col = col + Ember * (g * k.Glow);

        if (edge > -k.Border)
            col = Col.Mix(col, Frame, 0.8);

        /* The ring's shadow on the tile, down and to the right. */
        if (k.Shadow > 0) {
            double sx = dx - s * 0.02, sy = dy - s * 0.035;
            double st = Math.Abs((Math.Sqrt(sx * sx + sy * sy) - rc) / w);
            col = col * (1 - 0.6 * k.Shadow * Smooth(1.35, 0.7, st));
        }

        double t = (d - rc) / w;
        if (Math.Abs(t) >= 1)
            return col;

        /* The band: a flattened round section (a superellipse), lit from the top left. */
        const double p = 2.6, depth = 0.9;
        double at = Math.Abs(t);
        double h = Math.Pow(1 - Math.Pow(at, p), 1 / p);
        double nr = depth * Math.Pow(at, p - 1) * Math.Sign(t), nz = Math.Pow(h, p - 1);
        double nl = Math.Sqrt(nr * nr + nz * nz);
        nr /= nl; nz /= nl;
        double ux = dx / d, uy = dy / d;
        double nx = ux * nr, ny = uy * nr;
        double lx = -0.5, ly = -0.72, lz = 0.62, ll = Math.Sqrt(lx * lx + ly * ly + lz * lz);
        lx /= ll; ly /= ll; lz /= ll;
        double diffuse = Math.Max(0, nx * lx + ny * ly + nz * lz);
        double rx = 2 * nz * nx, ry = 2 * nz * ny, rz = 2 * nz * nz - 1;
        double spec = Math.Pow(Math.Max(0, rx * lx + ry * ly + rz * lz), 14);
        double sky = Smooth(0.3, -0.8, ry);
        /* A faint second light from the bottom right picks out the far edges. */
        double rim = Math.Pow(Math.Max(0, (rx * 0.62 + ry * 0.7 + rz * 0.35) / 1.0), 6);
        col = Gold(0.04 + 0.42 * diffuse + 0.3 * sky + 0.85 * spec + 0.22 * rim);

        if (k.Runes) {
            /* Runes along the band, read clockwise, their tops outward. */
            double height = 2 * w * 0.56, pitch0 = height * 1.1;
            int count = (int)Math.Floor(2 * Math.PI * rc / pitch0);
            double pitch = 2 * Math.PI * rc / count;
            double u = (Math.Atan2(dy, dx) + Math.PI) * rc / pitch;
            int slot = (int)Math.Floor(u) % count;
            double gx = (u - Math.Floor(u) - 0.5) * pitch / height, gy = (d - rc) / height;
            double rd = RuneDistance((slot * 5 + 3) % Runes.Length, gx, gy);
            double glow = Math.Exp(-Math.Pow(rd / 0.18, 2));
            col = Col.Mix(col, RuneGlow, 0.4 * glow);
            if (rd < 0.08)
                col = RuneCore;
        }
        return col;
    }

    public static Bitmap Draw(int size)
    {
        const int n = 8;
        Look k = For(size);
        Bitmap bmp = new Bitmap(size, size, PixelFormat.Format32bppArgb);
        for (int py = 0; py < size; py++)
            for (int px = 0; px < size; px++) {
                Col sum = new Col(0, 0, 0);
                double cover = 0;
                for (int j = 0; j < n; j++)
                    for (int i = 0; i < n; i++) {
                        double a;
                        Col c = Shade(k, px + (i + 0.5) / n, py + (j + 0.5) / n, out a);
                        sum = sum + c * a;
                        cover += a;
                    }
                if (cover == 0) {
                    bmp.SetPixel(px, py, Color.FromArgb(0, 0, 0, 0));
                    continue;
                }
                Col c0 = sum * (1 / cover);
                bmp.SetPixel(px, py, Color.FromArgb((int)Math.Round(255 * cover / (n * n)), Srgb(c0.R), Srgb(c0.G), Srgb(c0.B)));
            }
        return bmp;
    }

    /* One image of the .ico: 256 px as PNG, the others as a 32-bit DIB with its mask. */
    static byte[] Entry(Bitmap bmp)
    {
        int size = bmp.Width;
        MemoryStream ms = new MemoryStream();
        if (size >= 256) {
            bmp.Save(ms, ImageFormat.Png);
            return ms.ToArray();
        }
        BinaryWriter w = new BinaryWriter(ms);
        int maskRow = (size + 31) / 32 * 4;
        w.Write(40); w.Write(size); w.Write(size * 2); w.Write((short)1); w.Write((short)32);
        w.Write(0); w.Write(size * size * 4 + maskRow * size); w.Write(0); w.Write(0); w.Write(0); w.Write(0);
        for (int y = size - 1; y >= 0; y--)
            for (int x = 0; x < size; x++) {
                Color c = bmp.GetPixel(x, y);
                w.Write(c.B); w.Write(c.G); w.Write(c.R); w.Write(c.A);
            }
        for (int y = size - 1; y >= 0; y--) {
            byte[] row = new byte[maskRow];
            for (int x = 0; x < size; x++)
                if (bmp.GetPixel(x, y).A == 0)
                    row[x / 8] |= (byte)(0x80 >> (x % 8));
            w.Write(row);
        }
        return ms.ToArray();
    }

    public static Bitmap[] WriteIco(string path, int[] sizes)
    {
        Bitmap[] images = new Bitmap[sizes.Length];
        List<byte[]> data = new List<byte[]>();
        for (int i = 0; i < sizes.Length; i++) {
            images[i] = Draw(sizes[i]);
            data.Add(Entry(images[i]));
        }
        using (BinaryWriter w = new BinaryWriter(File.Create(path))) {
            w.Write((short)0); w.Write((short)1); w.Write((short)sizes.Length);
            int offset = 6 + 16 * sizes.Length;
            for (int i = 0; i < sizes.Length; i++) {
                w.Write((byte)(sizes[i] >= 256 ? 0 : sizes[i]));
                w.Write((byte)(sizes[i] >= 256 ? 0 : sizes[i]));
                w.Write((byte)0); w.Write((byte)0); w.Write((short)1); w.Write((short)32);
                w.Write(data[i].Length); w.Write(offset);
                offset += data[i].Length;
            }
            foreach (byte[] d in data)
                w.Write(d);
        }
        return images;
    }

    /* Every size at 1:1 on a dark and a light background, and the small ones enlarged. */
    public static void WritePreview(string path, Bitmap[] images)
    {
        const int gap = 24, zoom = 8;
        int width = gap, tall = 0;
        foreach (Bitmap b in images) { width += b.Width + gap; tall = Math.Max(tall, b.Height); }
        int zoomed = gap, zoomTall = 0;
        foreach (Bitmap b in images)
            if (b.Width <= 48) { zoomed += b.Width * zoom + gap; zoomTall = Math.Max(zoomTall, b.Height * zoom); }
        width = Math.Max(width, zoomed);
        int rowH = tall + 2 * gap, height = 2 * rowH + zoomTall + 2 * gap;
        using (Bitmap sheet = new Bitmap(width, height, PixelFormat.Format32bppArgb))
        using (Graphics g = Graphics.FromImage(sheet)) {
            g.Clear(Color.FromArgb(32, 32, 32));
            using (SolidBrush light = new SolidBrush(Color.FromArgb(243, 243, 243)))
                g.FillRectangle(light, 0, rowH, width, rowH);
            g.InterpolationMode = InterpolationMode.NearestNeighbor;
            g.PixelOffsetMode = PixelOffsetMode.Half;
            for (int row = 0; row < 2; row++) {
                int x = gap;
                foreach (Bitmap b in images) {
                    g.DrawImage(b, x, row * rowH + gap + (tall - b.Height) / 2, b.Width, b.Height);
                    x += b.Width + gap;
                }
            }
            int zx = gap;
            foreach (Bitmap b in images)
                if (b.Width <= 48) {
                    g.DrawImage(b, zx, 2 * rowH + gap + (zoomTall - b.Height * zoom) / 2, b.Width * zoom, b.Height * zoom);
                    zx += b.Width * zoom + gap;
                }
            sheet.Save(path, ImageFormat.Png);
        }
    }
}
'@

$ico = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\launcher\ModManager.ico'))
$images = [IconArt]::WriteIco($ico, [int[]]@(16, 24, 32, 48, 64, 128, 256))
"wrote $ico"
if ($Preview) {
    $sheet = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Preview)
    [IconArt]::WritePreview($sheet, $images)
    "wrote $sheet"
}
