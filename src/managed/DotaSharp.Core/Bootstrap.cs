using System;
using System.Runtime.InteropServices;
using System.Text;

namespace DotaSharp.Core;

public static unsafe class Bootstrap
{
    [StructLayout(LayoutKind.Sequential)]
    public struct NativeApi
    {
        public uint Version;
        public uint Size;
        public delegate* unmanaged<byte*, void> Log;
    }

    [UnmanagedCallersOnly]
    public static int Initialize(NativeApi* api)
    {
        try
        {
            if (api == null || api->Size < sizeof(NativeApi) ||
                api->Version != 1 || api->Log == null)
                return 1;

            byte[] line = Encoding.UTF8.GetBytes($"DotaSharp.Core running on .NET {Environment.Version}\0");
            fixed (byte* message = line)
                api->Log(message);
            return 0;
        }
        catch
        {
            return 2;
        }
    }

    [UnmanagedCallersOnly]
    public static int Shutdown()
    {
        // Initialize borrows the callback for one synchronous call only.
        return 0;
    }
}
