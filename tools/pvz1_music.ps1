# Renders the first game's music with the bass.dll of the user's own copy. 32-bit PowerShell
# only: that library is 32-bit. Called by last_world_music.py; one job per line of the list:
#   <wav file>|<first order>|<channels that sound, "a-b,c-d">
#   <wav file>|sample|<ogg file>
param([string]$Bass, [string]$Module, [string]$Jobs, [int]$Rate = 32000)
$ErrorActionPreference = 'Stop'
if ([IntPtr]::Size -ne 4) { throw 'pvz1_music.ps1 needs the 32-bit PowerShell' }
Add-Type -TypeDefinition @"
using System; using System.IO; using System.Collections.Generic; using System.Runtime.InteropServices;
public static class Pvz1Music {
  [DllImport("kernel32", CharSet=CharSet.Unicode, SetLastError=true)] static extern IntPtr LoadLibrary(string f);
  [DllImport("bass.dll")] static extern bool BASS_Init(int dev, uint freq, uint flags, IntPtr win, IntPtr guid);
  [DllImport("bass.dll")] static extern bool BASS_Free();
  [DllImport("bass.dll")] static extern int BASS_ErrorGetCode();
  [DllImport("bass.dll")] static extern uint BASS_GetVersion();
  [DllImport("bass.dll", CharSet=CharSet.Ansi)] static extern uint BASS_MusicLoad(bool mem, string file, uint off, uint len, uint flags, uint freq);
  [DllImport("bass.dll")] static extern bool BASS_MusicFree(uint h);
  [DllImport("bass.dll")] static extern bool BASS_MusicSetAttribute(uint h, uint attrib, uint value);
  [DllImport("bass.dll")] static extern uint BASS_MusicGetOrderPosition(uint h);
  [DllImport("bass.dll")] static extern bool BASS_ChannelSetPosition(uint h, ulong pos);
  [DllImport("bass.dll")] static extern int BASS_ChannelGetData(uint h, byte[] buf, uint len);
  public static void Open(string dll, int rate) {
    if (LoadLibrary(dll) == IntPtr.Zero) throw new Exception("cannot load " + dll);
    if (!BASS_Init(0, (uint)rate, 0, IntPtr.Zero, IntPtr.Zero)) throw new Exception("BASS_Init " + BASS_ErrorGetCode());
    Console.WriteLine("bass " + BASS_GetVersion().ToString("x"));
  }
  public static void Close() { BASS_Free(); }
  [DllImport("bass.dll", CharSet=CharSet.Ansi)] static extern uint BASS_StreamCreateFile(bool mem, string file, uint off, uint len, uint flags);
  [DllImport("bass.dll")] static extern bool BASS_StreamFree(uint h);
  [DllImport("bass.dll")] static extern bool BASS_ChannelGetInfo(uint h, uint[] info);
  public static void Sample(string ogg, string wav) {
    uint h = BASS_StreamCreateFile(false, ogg, 0, 0, 0x200000);
    if (h == 0) throw new Exception("BASS_StreamCreateFile " + ogg + " " + BASS_ErrorGetCode());
    var info = new uint[8]; BASS_ChannelGetInfo(h, info);          // rate, channels
    var all = new MemoryStream(); var buf = new byte[65536]; int n;
    while ((n = BASS_ChannelGetData(h, buf, (uint)buf.Length)) > 0) all.Write(buf, 0, n);
    BASS_StreamFree(h);
    using (var f = new BinaryWriter(File.Create(wav))) {
      int size = (int)all.Length, block = (int)info[1] * 2;
      f.Write(new char[]{'R','I','F','F'}); f.Write(36 + size); f.Write(new char[]{'W','A','V','E','f','m','t',' '}); f.Write(16);
      f.Write((short)1); f.Write((short)info[1]); f.Write((int)info[0]); f.Write((int)info[0] * block); f.Write((short)block); f.Write((short)16);
      f.Write(new char[]{'d','a','t','a'}); f.Write(size); f.Write(all.ToArray());
    }
    Console.WriteLine(Path.GetFileName(wav) + " " + all.Length / 2 / Math.Max(1, info[1]) + " -1 " + info[1] + " " + info[0]);
  }
  public static void Render(string module, string wav, int order, bool[] on, int rate) {
    uint h = BASS_MusicLoad(false, module, 0, 0, 0x200000 | 0x200 | 4, (uint)rate);   // decode, ramp, loop
    if (h == 0) throw new Exception("BASS_MusicLoad " + BASS_ErrorGetCode());
    int channels = 0;
    for (uint c = 0; c < 64; c++) if (BASS_MusicSetAttribute(h, 0x100 + c, c < on.Length && on[c] ? 100u : 0u)) channels++;
    if (!BASS_ChannelSetPosition(h, 0x80000000u | (uint)order)) throw new Exception("position " + BASS_ErrorGetCode());
    var seen = new Dictionary<uint, long>(); uint last = 0xffffffff; long frames = 0, loop = -1;
    var buf = new byte[256];
    using (var f = new Adpcm(wav, rate)) {
      while (frames < (long)rate * 420) {
        int n = BASS_ChannelGetData(h, buf, (uint)buf.Length);
        if (n <= 0) break;
        uint at = BASS_MusicGetOrderPosition(h);
        if (at != last) { long old; if (seen.TryGetValue(at, out old)) { loop = old; break; } seen[at] = frames; last = at; }
        for (int i = 0; i + 3 < n; i += 4) f.Add((short)(buf[i] | buf[i + 1] << 8), (short)(buf[i + 2] | buf[i + 3] << 8));
        frames += n / 4;
      }
    }
    BASS_MusicFree(h);
    Console.WriteLine(Path.GetFileName(wav) + " " + frames + " " + loop + " " + channels + " " + (last & 0xffff));
  }
}
// IMA ADPCM, two channels: a quarter of the size, and SDL opens it by itself.
public class Adpcm : IDisposable {
  const int Block = 1024, PerBlock = (Block - 8) + 1;
  static readonly int[] Move = {-1, -1, -1, -1, 2, 4, 6, 8};
  static readonly int[] Steps = {7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767};
  BinaryWriter f; int rate, filled; long frames; uint bytes;
  short[,] pcm = new short[2, PerBlock]; int[] index = new int[2];
  public Adpcm(string path, int hz) { rate = hz; f = new BinaryWriter(File.Create(path)); f.Write(new byte[60]); }
  public void Add(short l, short r) { pcm[0, filled] = l; pcm[1, filled] = r; frames++; if (++filled == PerBlock) Flush(); }
  void Flush() {
    var o = new byte[Block];
    for (int c = 0; c < 2; c++) {
      int at = pcm[c, 0], ix = index[c];
      o[c * 4] = (byte)at; o[c * 4 + 1] = (byte)(at >> 8); o[c * 4 + 2] = (byte)ix;
      for (int i = 1; i < PerBlock; i++) {
        int step = Steps[ix], d = pcm[c, i] - at, code = 0, change = step >> 3;
        if (d < 0) { code = 8; d = -d; }
        if (d >= step) { code |= 4; d -= step; change += step; }
        if (d >= step >> 1) { code |= 2; d -= step >> 1; change += step >> 1; }
        if (d >= step >> 2) { code |= 1; change += step >> 2; }
        at = Math.Max(-32768, Math.Min(32767, (code & 8) != 0 ? at - change : at + change));
        ix = Math.Max(0, Math.Min(88, ix + Move[code & 7]));
        int n = i - 1; o[8 + (n / 8) * 8 + c * 4 + (n % 8) / 2] |= (byte)(code << ((n & 1) * 4));
      }
      index[c] = ix;
    }
    f.Write(o); bytes += Block; filled = 0; Array.Clear(pcm, 0, pcm.Length);
  }
  public void Dispose() {
    if (filled > 0) Flush();
    f.Seek(0, SeekOrigin.Begin);
    f.Write(new char[]{'R','I','F','F'}); f.Write(52 + bytes); f.Write(new char[]{'W','A','V','E','f','m','t',' '}); f.Write(20);
    f.Write((short)0x11); f.Write((short)2); f.Write(rate); f.Write((int)((long)rate * Block / PerBlock)); f.Write((short)Block); f.Write((short)4);
    f.Write((short)2); f.Write((short)PerBlock);
    f.Write(new char[]{'f','a','c','t'}); f.Write(4); f.Write((uint)frames);
    f.Write(new char[]{'d','a','t','a'}); f.Write(bytes); f.Close();
  }
}
"@
[Pvz1Music]::Open($Bass, $Rate)
try {
    foreach ($line in [IO.File]::ReadAllLines($Jobs)) {
        $wav, $order, $ranges = $line.Split('|')
        if ($order -eq 'sample') { [Pvz1Music]::Sample($ranges, $wav); continue }
        $on = New-Object 'bool[]' 64
        foreach ($r in $ranges.Split(',')) { $a, $b = $r.Split('-'); for ($i = [int]$a; $i -le [int]$b; $i++) { $on[$i] = $true } }
        [Pvz1Music]::Render($Module, $wav, [int]$order, $on, $Rate)
    }
} finally { [Pvz1Music]::Close() }
