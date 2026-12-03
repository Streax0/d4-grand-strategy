$gameDir = 'C:\Program Files (x86)\Steam\steamapps\common\Democracy 4'
$env:PATH = "$gameDir;" + $env:PATH
Set-Location $gameDir

$code = @"
using System;
using System.Runtime.InteropServices;

public class CairoChecker {
    [DllImport("kernel32.dll", CharSet = CharSet.Auto, SetLastError = true)]
    public static extern bool SetDllDirectory(string lpPathName);

    [DllImport("rsvg-2.0.dll", CallingConvention = CallingConvention.Cdecl)]
    public static extern IntPtr rsvg_handle_new_from_file(string filename, out IntPtr error);

    [DllImport("rsvg-2.0.dll", CallingConvention = CallingConvention.Cdecl)]
    public static extern bool rsvg_handle_render_cairo(IntPtr handle, IntPtr cr);

    public struct RsvgDimensionData {
        public int width;
        public int height;
        public double em;
        public double ex;
    }

    [DllImport("rsvg-2.0.dll", CallingConvention = CallingConvention.Cdecl)]
    public static extern void rsvg_handle_get_dimensions(IntPtr handle, out RsvgDimensionData dim);

    [DllImport("cairo.dll", CallingConvention = CallingConvention.Cdecl)]
    public static extern IntPtr cairo_image_surface_create(int format, int width, int height);

    [DllImport("cairo.dll", CallingConvention = CallingConvention.Cdecl)]
    public static extern IntPtr cairo_create(IntPtr target);

    [DllImport("cairo.dll", CallingConvention = CallingConvention.Cdecl)]
    public static extern void cairo_scale(IntPtr cr, double sx, double sy);

    [DllImport("cairo.dll", CallingConvention = CallingConvention.Cdecl)]
    public static extern void cairo_destroy(IntPtr cr);

    [DllImport("cairo.dll", CallingConvention = CallingConvention.Cdecl)]
    public static extern void cairo_surface_destroy(IntPtr surface);

    [DllImport("cairo.dll", CallingConvention = CallingConvention.Cdecl)]
    public static extern IntPtr cairo_image_surface_get_data(IntPtr surface);

    [DllImport("gobject-2.0.dll", CallingConvention = CallingConvention.Cdecl)]
    public static extern void g_object_unref(IntPtr obj);

    public static int RenderAsGame(string path, int targetW, int targetH) {
        IntPtr err;
        IntPtr handle = rsvg_handle_new_from_file(path, out err);
        if (handle == IntPtr.Zero) return -1;

        RsvgDimensionData dim;
        rsvg_handle_get_dimensions(handle, out dim);
        if (dim.width <= 0 || dim.height <= 0) {
            g_object_unref(handle);
            return -2;
        }

        IntPtr surface = cairo_image_surface_create(0, targetW, targetH);
        IntPtr cr = cairo_create(surface);

        double sx = (double)targetW / (double)dim.width;
        double sy = (double)targetH / (double)dim.height;
        cairo_scale(cr, sx, sy);

        rsvg_handle_render_cairo(handle, cr);

        IntPtr dataPtr = cairo_image_surface_get_data(surface);
        int nonZero = 0;
        int totalBytes = targetW * targetH * 4;
        byte[] buffer = new byte[totalBytes];
        Marshal.Copy(dataPtr, buffer, 0, totalBytes);

        for (int i = 0; i < totalBytes; i += 4) {
            if (buffer[i] != 0 || buffer[i+1] != 0 || buffer[i+2] != 0 || buffer[i+3] != 0) {
                nonZero++;
            }
        }

        cairo_destroy(cr);
        cairo_surface_destroy(surface);
        g_object_unref(handle);

        return nonZero;
    }
}
"@

Add-Type -TypeDefinition $code
[CairoChecker]::SetDllDirectory($gameDir)

$svgDir = 'c:\Users\damia\OneDrive\Pulpit\mod\data\svg'
$files = Get-ChildItem -Path $svgDir -Filter '*.svg'

$blankFiles = @()
foreach ($f in $files) {
    $px = [CairoChecker]::RenderAsGame($f.FullName, 100, 100)
    if ($px -le 0) {
        $blankFiles += $f.Name
    }
}

Write-Host "Total blank in mod data/svg: $($blankFiles.Count)"
$blankFiles | Out-File 'c:\Users\damia\OneDrive\Pulpit\mod\src\blank_list.txt'
