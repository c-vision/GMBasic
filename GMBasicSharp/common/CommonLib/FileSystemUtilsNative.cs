// FILE: CommonLib.FileSystemUtilsNative.cs
// Bridge P/Invoke a gmb_fsabi_* del runtime C condiviso (`gmb_fs_abi.c`).

using System;
using System.Runtime.InteropServices;
using System.Text;

namespace CommonLib;

internal static class FileSystemUtilsNative
{
    private const string Lib = "gmb_runtime_core";

    static FileSystemUtilsNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(FileSystemUtilsNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    private static string Utf8(byte[] buf)
    {
        var len = Array.IndexOf(buf, (byte)0);
        if (len < 0) len = buf.Length;
        return Encoding.UTF8.GetString(buf, 0, len);
    }

    private static string Read(Func<byte[], nuint, int> call, int size = 4096)
    {
        var buf = new byte[size];
        call(buf, (nuint)buf.Length);
        return Utf8(buf);
    }

    [DllImport(Lib, EntryPoint = "gmb_fsabi_normalize", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_normalize([MarshalAs(UnmanagedType.LPUTF8Str)] string path, byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_fsabi_resolve_file", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_resolve_file([MarshalAs(UnmanagedType.LPUTF8Str)] string fileName,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string defaultDir,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string searchJoined, byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_fsabi_cwd", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_cwd(byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_fsabi_set_cwd", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_set_cwd([MarshalAs(UnmanagedType.LPUTF8Str)] string path);

    [DllImport(Lib, EntryPoint = "gmb_fsabi_project_path", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_project_path([MarshalAs(UnmanagedType.LPUTF8Str)] string appPath, byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_fsabi_source_project_root", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_source_project_root([MarshalAs(UnmanagedType.LPUTF8Str)] string startDir, byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_fsabi_delete_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_delete_dir([MarshalAs(UnmanagedType.LPUTF8Str)] string path, int recursive);

    [DllImport(Lib, EntryPoint = "gmb_fsabi_move_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_move_dir([MarshalAs(UnmanagedType.LPUTF8Str)] string src, [MarshalAs(UnmanagedType.LPUTF8Str)] string dst);

    [DllImport(Lib, EntryPoint = "gmb_fsabi_copy_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_copy_dir([MarshalAs(UnmanagedType.LPUTF8Str)] string src,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string dst, int copySubdirs, int overwrite);

    [DllImport(Lib, EntryPoint = "gmb_fsabi_dir_size", CallingConvention = CallingConvention.Cdecl)]
    private static extern long p_dir_size([MarshalAs(UnmanagedType.LPUTF8Str)] string path, int recursive);

    [DllImport(Lib, EntryPoint = "gmb_fsabi_delete_file", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_delete_file([MarshalAs(UnmanagedType.LPUTF8Str)] string path);

    [DllImport(Lib, EntryPoint = "gmb_fsabi_move_file", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_move_file([MarshalAs(UnmanagedType.LPUTF8Str)] string src, [MarshalAs(UnmanagedType.LPUTF8Str)] string dst);

    [DllImport(Lib, EntryPoint = "gmb_fsabi_copy_file", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_copy_file([MarshalAs(UnmanagedType.LPUTF8Str)] string src,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string dst, int overwrite);

    [DllImport(Lib, EntryPoint = "gmb_fsabi_count_lines", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_count_lines([MarshalAs(UnmanagedType.LPUTF8Str)] string path);

    [DllImport(Lib, EntryPoint = "gmb_fsabi_file_size", CallingConvention = CallingConvention.Cdecl)]
    private static extern long p_file_size([MarshalAs(UnmanagedType.LPUTF8Str)] string path);

    [DllImport(Lib, EntryPoint = "gmb_fsabi_file_exists", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_file_exists([MarshalAs(UnmanagedType.LPUTF8Str)] string path);

    [DllImport(Lib, EntryPoint = "gmb_fsabi_dir_exists", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_dir_exists([MarshalAs(UnmanagedType.LPUTF8Str)] string path);

    [DllImport(Lib, EntryPoint = "gmb_fsabi_mkdir_p", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_mkdir_p([MarshalAs(UnmanagedType.LPUTF8Str)] string path);

    [DllImport(Lib, EntryPoint = "gmb_fsabi_create_empty_file", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_create_empty_file([MarshalAs(UnmanagedType.LPUTF8Str)] string path);

    internal static string Normalize(string path) => Read((b, c) => p_normalize(path ?? "", b, c));
    internal static string ResolveFile(string fileName, string defaultDir, string searchJoined)
        => Read((b, c) => p_resolve_file(fileName, defaultDir, searchJoined, b, c));
    internal static string Cwd() => Read((b, c) => p_cwd(b, c));
    internal static bool SetCwd(string path) => p_set_cwd(path) != 0;
    internal static string ProjectPath(string appPath) => Read((b, c) => p_project_path(appPath, b, c));
    internal static string SourceProjectRoot(string startDir) => Read((b, c) => p_source_project_root(startDir, b, c));
    internal static int DeleteDir(string path, bool recursive) => p_delete_dir(path, recursive ? 1 : 0);
    internal static int MoveDir(string src, string dst) => p_move_dir(src, dst);
    internal static int CopyDir(string src, string dst, bool copySubDirs, bool overwrite)
        => p_copy_dir(src, dst, copySubDirs ? 1 : 0, overwrite ? 1 : 0);
    internal static long DirSize(string path, bool recursive) => p_dir_size(path, recursive ? 1 : 0);
    internal static int DeleteFile(string path) => p_delete_file(path);
    internal static int MoveFile(string src, string dst) => p_move_file(src, dst);
    internal static int CopyFile(string src, string dst, bool overwrite) => p_copy_file(src, dst, overwrite ? 1 : 0);
    internal static int CountLines(string path) => p_count_lines(path);
    internal static long FileSize(string path) => p_file_size(path);
    internal static bool FileExists(string path) => p_file_exists(path) != 0;
    internal static bool DirExists(string path) => p_dir_exists(path) != 0;
    internal static bool MkdirP(string path) => p_mkdir_p(path) != 0;
    internal static int CreateEmptyFile(string path) => p_create_empty_file(path);
    [DllImport(Lib, EntryPoint = "gmb_fsabi_same_path", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_same_path([MarshalAs(UnmanagedType.LPUTF8Str)] string a, [MarshalAs(UnmanagedType.LPUTF8Str)] string b);
    [DllImport(Lib, EntryPoint = "gmb_fsabi_list_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_list_dir([MarshalAs(UnmanagedType.LPUTF8Str)] string dir,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? pattern, int kind, int recursive,
        out IntPtr items, out int count);
    [DllImport(Lib, EntryPoint = "gmb_fsabi_list_dir_multi", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_list_dir_multi([MarshalAs(UnmanagedType.LPUTF8Str)] string dir,
        IntPtr patterns, int patternCount, int kind, int recursive, out IntPtr items, out int count);
    [DllImport(Lib, EntryPoint = "gmb_fsabi_read_lines", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_read_lines([MarshalAs(UnmanagedType.LPUTF8Str)] string path,
        out IntPtr items, out int count);
    [DllImport(Lib, EntryPoint = "gmb_fsabi_free_list", CallingConvention = CallingConvention.Cdecl)]
    private static extern void p_free_list(IntPtr items, int count);
    [DllImport(Lib, EntryPoint = "gmb_fsabi_read_all", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_read_all([MarshalAs(UnmanagedType.LPUTF8Str)] string path,
        out IntPtr data, out nuint len);
    [DllImport(Lib, EntryPoint = "gmb_fsabi_read_all_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_read_all_text([MarshalAs(UnmanagedType.LPUTF8Str)] string path,
        out IntPtr text, out nuint len);
    [DllImport(Lib, EntryPoint = "gmb_fsabi_write_all", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_write_all([MarshalAs(UnmanagedType.LPUTF8Str)] string path,
        byte[] data, nuint len, int append);
    [DllImport(Lib, EntryPoint = "gmb_fsabi_write_lines", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_write_lines([MarshalAs(UnmanagedType.LPUTF8Str)] string path,
        IntPtr items, int count, int append);
    [DllImport(Lib, EntryPoint = "gmb_fsabi_write_encoded_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_write_encoded_text([MarshalAs(UnmanagedType.LPUTF8Str)] string path,
        byte[]? pre, nuint preLen, byte[]? data, nuint len, int append);
    [DllImport(Lib, EntryPoint = "gmb_fsabi_write_encoded_lines", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_write_encoded_lines([MarshalAs(UnmanagedType.LPUTF8Str)] string path,
        byte[]? pre, nuint preLen, byte[]? nl, nuint nlLen,
        IntPtr lines, IntPtr lens, int count, int append);
    [DllImport(Lib, EntryPoint = "gmb_fsabi_trim_trailing_seps", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_trim_trailing_seps([MarshalAs(UnmanagedType.LPUTF8Str)] string path, byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_fsabi_path_dirname", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_path_dirname([MarshalAs(UnmanagedType.LPUTF8Str)] string path, byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_fsabi_path_parent_of_file_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_path_parent_of_file_dir([MarshalAs(UnmanagedType.LPUTF8Str)] string path, byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_fsabi_path_extension", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_path_extension([MarshalAs(UnmanagedType.LPUTF8Str)] string path, byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_fsabi_path_filename", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_path_filename([MarshalAs(UnmanagedType.LPUTF8Str)] string path, byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_fsabi_path_filename_noext", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_path_filename_noext([MarshalAs(UnmanagedType.LPUTF8Str)] string path, byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_fsabi_path_change_extension", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_path_change_extension([MarshalAs(UnmanagedType.LPUTF8Str)] string path,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? ext, byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_fsabi_path_combine_joined", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_path_combine_joined([MarshalAs(UnmanagedType.LPUTF8Str)] string joined, byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_fsabi_path_join", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_path_join([MarshalAs(UnmanagedType.LPUTF8Str)] string? a,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? b, byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_fsabi_path_is_rooted", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_path_is_rooted([MarshalAs(UnmanagedType.LPUTF8Str)] string path);
    [DllImport(Lib, EntryPoint = "gmb_fsabi_relative_path", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_relative_path([MarshalAs(UnmanagedType.LPUTF8Str)] string relativeTo,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string path, byte[] buf, nuint cap);
    [DllImport(Lib, EntryPoint = "gmb_fsabi_write_if_changed", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_write_if_changed([MarshalAs(UnmanagedType.LPUTF8Str)] string dst, byte[] content, nuint len);
    [DllImport(Lib, EntryPoint = "gmb_fsabi_temp_dir", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_temp_dir([Out] byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_fsabi_temp_file", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_temp_file([Out] byte[] buf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_fsabi_file_time_ticks", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_file_time_ticks([MarshalAs(UnmanagedType.LPUTF8Str)] string path,
        int which, out long ticks);

    [DllImport(Lib, EntryPoint = "gmb_fs_read_slice_alloc", CallingConvention = CallingConvention.Cdecl)]
    private static extern long p_read_slice_alloc([MarshalAs(UnmanagedType.LPUTF8Str)] string path,
        long start, long count, out IntPtr data, out nuint len);
    [DllImport(Lib, EntryPoint = "gmb_fsabi_copy_if_newer", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_copy_if_newer([MarshalAs(UnmanagedType.LPUTF8Str)] string src, [MarshalAs(UnmanagedType.LPUTF8Str)] string dst);
    [DllImport(Lib, EntryPoint = "gmb_fsabi_copy_tree_newer", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_copy_tree_newer([MarshalAs(UnmanagedType.LPUTF8Str)] string src, [MarshalAs(UnmanagedType.LPUTF8Str)] string dst);
    [DllImport(Lib, EntryPoint = "gmb_fsabi_copy_top_files_newer", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_copy_top_files_newer([MarshalAs(UnmanagedType.LPUTF8Str)] string src, [MarshalAs(UnmanagedType.LPUTF8Str)] string dst);
    [DllImport(Lib, EntryPoint = "gmb_fsabi_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void p_fsabi_free(IntPtr p);
    [DllImport(Lib, EntryPoint = "gmb_fs_special_folder_parse", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_special_folder_parse([MarshalAs(UnmanagedType.LPUTF8Str)] string? name, out int value);
    [DllImport(Lib, EntryPoint = "gmb_fs_special_folder_invalid_error", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_special_folder_invalid_error([MarshalAs(UnmanagedType.LPUTF8Str)] string? name);
    [DllImport(Lib, EntryPoint = "gmb_fs_special_folder_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void p_special_folder_free(IntPtr p);
    [DllImport(Lib, EntryPoint = "gmb_fs_error_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_fs_error_text(int kind,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? a, [MarshalAs(UnmanagedType.LPUTF8Str)] string? b);
    [DllImport(Lib, EntryPoint = "gmb_fs_error_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void p_fs_error_free(IntPtr p);

    internal static string ErrorText(int kind, string? a = null, string? b = null)
    {
        var p = p_fs_error_text(kind, a, b);
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { p_fs_error_free(p); }
    }

    internal static bool SpecialFolderParse(string? name, out int value)
        => p_special_folder_parse(name, out value) != 0;

    internal static string SpecialFolderInvalidError(string? name)
    {
        var p = p_special_folder_invalid_error(name);
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { p_special_folder_free(p); }
    }
    internal static bool SamePath(string a, string b) => p_same_path(a, b) != 0;
    internal static string[] ListDir(string directoryPath, string? searchPattern, int kind, bool recursive)
    {
        var rc = p_list_dir(directoryPath, searchPattern, kind, recursive ? 1 : 0,
            out var items, out var count);
        if (rc == 0 || items == IntPtr.Zero || count <= 0)
        {
            if (items != IntPtr.Zero) p_free_list(items, count > 0 ? count : 0);
            return [];
        }
        try
        {
            var result = new string[count];
            for (var i = 0; i < count; i++)
            {
                var p = Marshal.ReadIntPtr(items, i * IntPtr.Size);
                result[i] = p == IntPtr.Zero ? string.Empty : Marshal.PtrToStringUTF8(p) ?? string.Empty;
            }
            return result;
        }
        finally { p_free_list(items, count); }
    }
    internal static string[] ListDirMulti(string directoryPath, string[] patterns, int kind, bool recursive)
    {
        if (patterns is null || patterns.Length == 0) return [];
        var n = patterns.Length;
        var ptrs = new IntPtr[n];
        var arr = Marshal.AllocHGlobal(IntPtr.Size * n);
        try
        {
            for (var i = 0; i < n; i++)
            {
                ptrs[i] = Marshal.StringToCoTaskMemUTF8(patterns[i] ?? "");
                Marshal.WriteIntPtr(arr, i * IntPtr.Size, ptrs[i]);
            }
            var rc = p_list_dir_multi(directoryPath, arr, n, kind, recursive ? 1 : 0,
                out var items, out var count);
            if (rc == 0 || items == IntPtr.Zero || count <= 0)
            {
                if (items != IntPtr.Zero) p_free_list(items, count > 0 ? count : 0);
                return [];
            }
            try
            {
                var result = new string[count];
                for (var i = 0; i < count; i++)
                {
                    var p = Marshal.ReadIntPtr(items, i * IntPtr.Size);
                    result[i] = p == IntPtr.Zero ? string.Empty : Marshal.PtrToStringUTF8(p) ?? string.Empty;
                }
                return result;
            }
            finally { p_free_list(items, count); }
        }
        finally
        {
            for (var i = 0; i < n; i++)
                if (ptrs[i] != IntPtr.Zero) Marshal.FreeCoTaskMem(ptrs[i]);
            Marshal.FreeHGlobal(arr);
        }
    }

    internal static string[] ReadLines(string path)
    {
        var rc = p_read_lines(path, out var items, out var count);
        if (rc == 2)
        {
            if (items != IntPtr.Zero) p_free_list(items, count > 0 ? count : 0);
            throw new FileNotFoundException($"Could not find file '{path}'.", path);
        }
        if (rc != 1 || items == IntPtr.Zero || count <= 0)
        {
            if (items != IntPtr.Zero) p_free_list(items, count > 0 ? count : 0);
            if (rc != 1) throw new IOException($"Impossibile leggere il file: {path}");
            return [];
        }
        try
        {
            var result = new string[count];
            for (var i = 0; i < count; i++)
            {
                var p = Marshal.ReadIntPtr(items, i * IntPtr.Size);
                result[i] = p == IntPtr.Zero ? string.Empty : Marshal.PtrToStringUTF8(p) ?? string.Empty;
            }
            return result;
        }
        finally { p_free_list(items, count); }
    }

    internal static byte[] ReadAllBytes(string path)
    {
        var rc = p_read_all(path, out var ptr, out var len);
        if (rc == 2) throw new FileNotFoundException($"Could not find file '{path}'.", path);
        if (rc != 1) throw new IOException($"Impossibile leggere il file: {path}");
        if (ptr == IntPtr.Zero || len == 0)
        {
            if (ptr != IntPtr.Zero) p_fsabi_free(ptr);
            return [];
        }
        try
        {
            var result = new byte[checked((int)len)];
            Marshal.Copy(ptr, result, 0, result.Length);
            return result;
        }
        finally { p_fsabi_free(ptr); }
    }

    internal static string ReadAllText(string path)
    {
        var rc = p_read_all_text(path, out var ptr, out var len);
        if (rc == 2) throw new FileNotFoundException($"Could not find file '{path}'.", path);
        if (rc != 1) throw new IOException($"Impossibile leggere il file: {path}");
        if (ptr == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(ptr, checked((int)len)) ?? string.Empty; }
        finally { p_fsabi_free(ptr); }
    }

    internal static void WriteAllBytes(string path, byte[] bytes, bool append = false)
    {
        var data = bytes ?? [];
        if (p_write_all(path, data, (nuint)data.Length, append ? 1 : 0) == 0)
            throw new IOException($"Impossibile scrivere il file: {path}");
    }

    internal static void WriteAllText(string path, string text, bool append = false)
        => WriteAllBytes(path, Encoding.UTF8.GetBytes(text ?? string.Empty), append);

    internal static void WriteEncodedText(string path, byte[] preamble, byte[] data, bool append)
    {
        if (p_write_encoded_text(path, preamble, (nuint)preamble.Length, data, (nuint)data.Length,
                append ? 1 : 0) == 0)
            throw new IOException($"Impossibile scrivere il file: {path}");
    }

    internal static void WriteEncodedLines(string path, byte[] preamble, byte[] newline,
        byte[][] lines, bool append)
    {
        var n = lines.Length;
        if (n == 0)
        {
            if (p_write_encoded_lines(path, preamble, (nuint)preamble.Length,
                    newline, (nuint)newline.Length, IntPtr.Zero, IntPtr.Zero, 0, append ? 1 : 0) == 0)
                throw new IOException($"Impossibile scrivere il file: {path}");
            return;
        }
        var pins = new GCHandle[n];
        var lineArr = Marshal.AllocHGlobal(IntPtr.Size * n);
        var lensArr = Marshal.AllocHGlobal(IntPtr.Size * n);
        try
        {
            for (var i = 0; i < n; i++)
            {
                var b = lines[i];
                if (b.Length > 0)
                {
                    pins[i] = GCHandle.Alloc(b, GCHandleType.Pinned);
                    Marshal.WriteIntPtr(lineArr, i * IntPtr.Size, pins[i].AddrOfPinnedObject());
                }
                else Marshal.WriteIntPtr(lineArr, i * IntPtr.Size, IntPtr.Zero);
                Marshal.WriteIntPtr(lensArr, i * IntPtr.Size, (IntPtr)b.Length);
            }
            if (p_write_encoded_lines(path, preamble, (nuint)preamble.Length,
                    newline, (nuint)newline.Length, lineArr, lensArr, n, append ? 1 : 0) == 0)
                throw new IOException($"Impossibile scrivere il file: {path}");
        }
        finally
        {
            for (var i = 0; i < n; i++) if (pins[i].IsAllocated) pins[i].Free();
            Marshal.FreeHGlobal(lineArr);
            Marshal.FreeHGlobal(lensArr);
        }
    }

    internal static void WriteLines(string path, IEnumerable<string> contents, bool append = false)
    {
        var list = contents as IList<string> ?? contents.ToList();
        var n = list.Count;
        if (n == 0)
        {
            if (p_write_lines(path, IntPtr.Zero, 0, append ? 1 : 0) == 0)
                throw new IOException($"Impossibile scrivere il file: {path}");
            return;
        }
        var ptrs = new IntPtr[n];
        var arr = Marshal.AllocHGlobal(IntPtr.Size * n);
        try
        {
            for (var i = 0; i < n; i++)
            {
                ptrs[i] = Marshal.StringToCoTaskMemUTF8(list[i] ?? string.Empty);
                Marshal.WriteIntPtr(arr, i * IntPtr.Size, ptrs[i]);
            }
            if (p_write_lines(path, arr, n, append ? 1 : 0) == 0)
                throw new IOException($"Impossibile scrivere il file: {path}");
        }
        finally
        {
            for (var i = 0; i < n; i++)
                if (ptrs[i] != IntPtr.Zero) Marshal.FreeCoTaskMem(ptrs[i]);
            Marshal.FreeHGlobal(arr);
        }
    }

    internal static string TrimTrailingSeps(string? path) => Read((b, c) => p_trim_trailing_seps(path ?? "", b, c));
    internal static string PathDirName(string? path) => Read((b, c) => p_path_dirname(path ?? "", b, c));
    internal static int ParentOfFileDir(string? path, out string parent)
    {
        var buf = new byte[4096];
        var rc = p_path_parent_of_file_dir(path ?? "", buf, (nuint)buf.Length);
        parent = Utf8(buf);
        return rc;
    }
    internal static string PathExtension(string? path) => Read((b, c) => p_path_extension(path ?? "", b, c));
    internal static string PathFileName(string? path) => Read((b, c) => p_path_filename(path ?? "", b, c));
    internal static string PathFileNameNoExt(string? path) => Read((b, c) => p_path_filename_noext(path ?? "", b, c));
    internal static string PathChangeExtension(string? path, string? ext)
        => Read((b, c) => p_path_change_extension(path ?? "", ext, b, c));
    internal static string PathCombineJoined(string joined) => Read((b, c) => p_path_combine_joined(joined, b, c));
    internal static string PathJoin(string? a, string? b) => Read((buf, cap) => p_path_join(a, b, buf, cap));
    internal static bool PathIsRooted(string? path) => p_path_is_rooted(path ?? "") != 0;
    internal static string RelativePath(string? relativeTo, string? path)
        => Read((b, c) => p_relative_path(relativeTo ?? "", path ?? "", b, c));
    internal static int WriteIfChanged(string dst, byte[] content) => p_write_if_changed(dst, content, (nuint)content.Length);
    internal static string TempDir() => Read((b, c) => p_temp_dir(b, c));
    internal static string TempFile() => Read((b, c) => p_temp_file(b, c));
    internal static bool FileTimeTicks(string path, int which, out long ticks)
        => p_file_time_ticks(path, which, out ticks) != 0;
    internal static long ReadSliceAlloc(string path, long start, long count, out IntPtr data, out nuint len)
        => p_read_slice_alloc(path, start, count, out data, out len);
    internal static void Free(IntPtr p) => p_fsabi_free(p);

    [DllImport(Lib, EntryPoint = "gmb_fs_read_bytes_count", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_read_bytes_count(int requested, long available);
    [DllImport(Lib, EntryPoint = "gmb_fs_write_bytes_count", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_write_bytes_count(int requested, int hasRequested, int length);
    internal static int ReadBytesCount(int requested, long available) => p_read_bytes_count(requested, available);
    internal static int WriteBytesCount(int requested, int hasRequested, int length)
        => p_write_bytes_count(requested, hasRequested, length);
    internal static int CopyIfNewer(string src, string dst) => p_copy_if_newer(src, dst);
    internal static string? CopyTreeNewer(string src, string dst)
    {
        var p = p_copy_tree_newer(src, dst);
        if (p == IntPtr.Zero) return null;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { p_fsabi_free(p); }
    }
    internal static string? CopyTopFilesNewer(string src, string dst)
    {
        var p = p_copy_top_files_newer(src, dst);
        if (p == IntPtr.Zero) return null;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { p_fsabi_free(p); }
    }
}
